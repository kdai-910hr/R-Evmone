#pragma once

#include <dcc/core/Partitioner.h>

#include "glog/logging.h"
#include <dcc/common/Percentile.h>
#include <dcc/core/Delay.h>
#include <dcc/core/Worker.h>

#include <dcc/protocol/Spectrum/Spectrum.h>

#include <chrono>
#include <thread>

namespace dcc {

template <class Workload> class SpectrumExecutor : public Worker {
  public:
    using WorkloadType = Workload;
    using DatabaseType = typename WorkloadType::DatabaseType;
    using StorageType = typename WorkloadType::StorageType;

    using TransactionType = SpectrumTransaction;
    static_assert(std::is_same<typename WorkloadType::TransactionType,
                               TransactionType>::value,
                  "Transaction types do not match.");

    using ContextType = typename DatabaseType::ContextType;
    using RandomType = typename DatabaseType::RandomType;

    using ProtocolType = Spectrum<DatabaseType>;

    SpectrumExecutor(
        std::size_t coordinator_id, std::size_t id, DatabaseType &db,
        const ContextType &context,
        std::vector<std::unique_ptr<TransactionType>> &transactions,
        std::vector<StorageType> &storages, std::atomic<uint32_t> &epoch,
        std::atomic<uint32_t> &lock_manager_status,
        std::atomic<uint32_t> &worker_status,
        std::atomic<uint32_t> &total_abort,
        std::atomic<uint32_t> &n_complete_workers,
        std::atomic<uint32_t> &n_started_workers,
        std::atomic<uint32_t> &NEXT_TX)
        : Worker(coordinator_id, id), db(db), context(context),
          transactions(transactions), storages(storages), epoch(epoch),
          lock_manager_status(lock_manager_status),
          worker_status(worker_status), total_abort(total_abort),
          n_complete_workers(n_complete_workers),
          n_started_workers(n_started_workers),
          partitioner(PartitionerFactory::create_partitioner(
              context.partitioner, coordinator_id, context.coordinator_num)),
          workload(coordinator_id, db, random, *partitioner),
          n_lock_manager(context.ariaFB_lock_manager),
          n_workers(context.worker_num - n_lock_manager),
          lock_manager_id(SpectrumHelper::worker_id_to_lock_manager_id(
              id, n_lock_manager, n_workers)),
          init_transaction(false),
          random(id), // make sure each worker has a different seed.
          // random(reinterpret_cast<uint64_t >(this)),
          protocol(db, context, *partitioner),
          delay(std::make_unique<SameDelay>(
              coordinator_id, context.coordinator_num, context.delay_time)),
          NEXT_TX(NEXT_TX) {}

    ~SpectrumExecutor() = default;

    void push_message(Message *message) override {}

    Message *pop_message() override { return nullptr; }

    void start() override {
        LOG(INFO) << "Spectrum " << id << " started. ";

        for (;;) {

            ExecutorStatus status;
            do {
                status = static_cast<ExecutorStatus>(worker_status.load());

                if (status == ExecutorStatus::EXIT) {
                    LOG(INFO) << "CalvinExecutor " << id << " exits. ";
                    return;
                }
            } while (status != ExecutorStatus::Analysis);

            n_started_workers.fetch_add(1);
            generate_transactions();
            n_complete_workers.fetch_add(1);

            // wait to Execute

            while (static_cast<ExecutorStatus>(worker_status.load()) !=
                   ExecutorStatus::Execute) {
                std::this_thread::yield();
            }

            n_started_workers.fetch_add(1);
            // work as lock manager
            if (id < n_lock_manager) {
                // schedule transactions
                schedule_calvin_transactions();
            } else {
                // work as executor
                run_calvin_transactions();
            }

            n_complete_workers.fetch_add(1);
        }

        LOG(INFO) << "Spectrum " << id << " exits. ";
    }

    void generate_transactions() {
        // single node
        if (context.coordinator_num == 1) {
            for (auto i = id; i < transactions.size();
                 i += context.worker_num) {
                auto partition_id = get_partition_id();
                // partition_ids[i] = partition_id;
                // change to kvstore tx
                transactions[i] = workload.next_transaction(
                    context, partition_id, storages[i]);
                // transactions[i] =
                //     workload.next_transaction_kvstore(context, partition_id,
                //     storages[i]);
                transactions[i]->set_id(i + 1); // tid starts from 1
                transactions[i]->set_txn_type(2);
                transactions[i]->set_tid_offset(i);
                transactions[i]->execution_phase = false;
                setupHandlers(*transactions[i]);
                transactions[i]->relevant = true;
                // transactions[i]->setup_process_requests_in_execution_phase();
            }
        }
        init_transaction = true;
    }

    // HZC add speculative execution

    void speculative_commit(TransactionType &txn) {
        // LOG(INFO)<<"writeSet: "<<txn.writeSet.size();
        for (auto i = 0u; i < txn.writeSet.size(); i++) {
            auto &writeKey = txn.writeSet[i];
            auto tableId = writeKey.get_table_id();
            auto partitionId = writeKey.get_partition_id();

            auto table = db.find_table(tableId, partitionId);
            auto key = writeKey.get_key();
            auto value = writeKey.get_value();

            // auto &tmp_key = *static_cast<const evmc::bytes32*>(key);
            // auto &tmp_val = *static_cast<const evmc::bytes32*>(value);
            // LOG(INFO)<<"sp key: "<<silkworm::to_hex(tmp_key);
            // LOG(INFO)<<"sp value: "<<silkworm::to_hex(tmp_val);

            if (table->addVersion(key, value, &txn, NEXT_TX) == 0) {
                txn.abort_flag = true;
                return;
            }
        }
    }

    bool finalCommit(TransactionType &txn) {
        // LOG(INFO)<<txn.id<<" "<<NEXT_TX.load()<<" "<<(txn.id !=
        // NEXT_TX.load());
        while (txn.id != NEXT_TX.load() && txn.abort_flag == false) {
            // wait
            // LOG(INFO)<<"!! "<<NEXT_TX.load()<<" "<<txn.id<<"
            // "<<txn.abort_flag;
        }
        if (txn.id == NEXT_TX.load() && txn.abort_flag == false) {
            NEXT_TX.fetch_add(1);
        }
        // LOG(INFO)<<"!! "<<txn.abort_flag;

        return true;
    }

    void localAbort(TransactionType &txn) {

        for (auto i = 0u; i < txn.writeSet.size(); i++) {
            auto &writeKey = txn.writeSet[i];
            auto tableId = writeKey.get_table_id();
            auto partitionId = writeKey.get_partition_id();

            auto table = db.find_table(tableId, partitionId);
            auto key = writeKey.get_key();
            auto value = writeKey.get_value();

            // print key & value
            // auto &tmp_key = *static_cast<const evmc::bytes32*>(key);
            // auto &tmp_val = *static_cast<const evmc::bytes32*>(value);
            // LOG(INFO)<<"remove key: "<<silkworm::to_hex(tmp_key);
            // LOG(INFO)<<"remove value: "<<silkworm::to_hex(tmp_val);
            table->UnlockAndRemove(key, &txn);
        }
        txn.reset();
    }

    void read_snapshot() {
        // load epoch
        auto cur_epoch = epoch.load();
        auto n_abort = total_abort.load();
        std::size_t count = 0;
        for (auto i = id; i < transactions.size(); i += context.worker_num) {
            // if (partitioner->has_master_partition(partition_ids[i]) == false)
            //   continue;
            transactions[i]->set_epoch(cur_epoch);
            transactions[i]->run_in_aria = true;

            // process_request();
            count++;

            // run transactions
            transactions[i]->execution_phase = true;
            auto result = transactions[i]->execute(id);

            if (result == TransactionResult::ABORT_NORETRY) {
                transactions[i]->abort_no_retry = true;
            }
        }

        // reserve
        count = 0;
        for (auto i = id; i < transactions.size(); i += context.worker_num) {
            // if (partitioner->has_master_partition(partition_ids[i]) == false)
            //   continue;

            if (transactions[i]->abort_no_retry) {
                continue;
            }

            count++;
            reserve_transaction(*transactions[i]);
        }
    }

    void reserve_transaction(TransactionType &txn) {

        if (context.aria_read_only_optmization && txn.is_read_only()) {
            LOG(INFO) << "HZC same k/v, early read return, no write";
            return;
        }

        std::vector<SpectrumRWKey> &readSet = txn.readSet;
        std::vector<SpectrumRWKey> &writeSet = txn.writeSet;

        // reserve reads;
        for (std::size_t i = 0u; i < readSet.size(); i++) {
            SpectrumRWKey &readKey = readSet[i];
            // if (readKey.get_local_index_read_bit()) {
            //   continue;
            // }

            auto tableId = readKey.get_table_id();
            auto partitionId = readKey.get_partition_id();
            auto table = db.find_table(tableId, partitionId);
            if (partitioner->has_master_partition(partitionId)) {
                std::atomic<uint64_t> &tid =
                    SpectrumHelper::get_metadata(table, readKey);
                readKey.set_tid(&tid);

                SpectrumHelper::reserve_read(tid, txn.epoch, txn.id);
            }
        }

        // reserve writes
        for (std::size_t i = 0u; i < writeSet.size(); i++) {
            SpectrumRWKey &writeKey = writeSet[i];
            auto tableId = writeKey.get_table_id();
            auto partitionId = writeKey.get_partition_id();
            auto table = db.find_table(tableId, partitionId);
            if (partitioner->has_master_partition(partitionId)) {
                std::atomic<uint64_t> &tid =
                    SpectrumHelper::get_metadata(table, writeKey);
                writeKey.set_tid(&tid);
                SpectrumHelper::reserve_write(tid, txn.epoch, txn.id);
            }
        }
    }

    void analyze_dependency(TransactionType &txn) {

        if (context.aria_read_only_optmization && txn.is_read_only()) {
            LOG(INFO) << "HZC never";
            return;
        }

        const std::vector<SpectrumRWKey> &readSet = txn.readSet;
        const std::vector<SpectrumRWKey> &writeSet = txn.writeSet;

        // analyze raw

        for (std::size_t i = 0u; i < readSet.size(); i++) {
            const SpectrumRWKey &readKey = readSet[i];
            if (readKey.get_local_index_read_bit()) {
                continue;
            }

            auto tableId = readKey.get_table_id();
            auto partitionId = readKey.get_partition_id();
            auto table = db.find_table(tableId, partitionId);

            if (partitioner->has_master_partition(partitionId)) {
                uint64_t tid =
                    SpectrumHelper::get_metadata(table, readKey).load();
                uint64_t epoch = SpectrumHelper::get_epoch(tid);
                uint64_t wts = SpectrumHelper::get_wts(tid);
                DCHECK(epoch == txn.epoch);
                if (epoch == txn.epoch && wts < txn.id && wts != 0) {
                    txn.raw = true;
                    break;
                }
            }
        }

        // analyze war and waw

        for (std::size_t i = 0u; i < writeSet.size(); i++) {
            const SpectrumRWKey &writeKey = writeSet[i];

            auto tableId = writeKey.get_table_id();
            auto partitionId = writeKey.get_partition_id();
            auto table = db.find_table(tableId, partitionId);

            if (partitioner->has_master_partition(partitionId)) {
                uint64_t tid =
                    SpectrumHelper::get_metadata(table, writeKey).load();
                uint64_t epoch = SpectrumHelper::get_epoch(tid);
                uint64_t rts = SpectrumHelper::get_rts(tid);
                uint64_t wts = SpectrumHelper::get_wts(tid);
                DCHECK(epoch == txn.epoch);
                if (epoch == txn.epoch && rts < txn.id && rts != 0) {
                    txn.war = true;
                }
                if (epoch == txn.epoch && wts < txn.id && wts != 0) {
                    // LOG(INFO)<<"wts: "<<wts<<", txn.id: "<<txn.id;
                    txn.waw = true;
                }
            }
        }
    }

    void commit_transactions() {
        std::size_t count = 0;
        for (auto i = id; i < transactions.size(); i += context.worker_num) {
            // if (partitioner->has_master_partition(partition_ids[i]) == false)
            //   continue;
            if (transactions[i]->abort_no_retry) {
                continue;
            }

            count++;

            analyze_dependency(*transactions[i]);
            // protocol.commit(*transactions[i]);
            // n_commit.fetch_add(1);
            // auto latency =
            //   std::chrono::duration_cast<std::chrono::microseconds>(
            //       std::chrono::steady_clock::now() -
            //       transactions[i]->startTime) .count();
            // percentile.add(latency);
        }

        count = 0;
        for (auto i = id; i < transactions.size(); i += context.worker_num) {
            // if (partitioner->has_master_partition(partition_ids[i]) == false)
            //   continue;
            if (transactions[i]->abort_no_retry) {
                n_abort_no_retry.fetch_add(1);
                continue;
            }
            count++;

            if (transactions[i]->waw) {
                protocol.abort(*transactions[i]);
                n_abort_lock.fetch_add(1);
                continue;
            }

            if (context.aria_snapshot_isolation) {
                protocol.commit(*transactions[i]);
                n_commit.fetch_add(1);
                auto latency =
                    std::chrono::duration_cast<std::chrono::microseconds>(
                        std::chrono::steady_clock::now() -
                        transactions[i]->startTime)
                        .count();
                percentile.add(latency);
            } else {
                if (context.aria_reordering_optmization) {
                    if (transactions[i]->war == false ||
                        transactions[i]->raw == false) {
                        protocol.commit(*transactions[i]);
                        n_commit.fetch_add(1);
                        auto latency = std::chrono::duration_cast<
                                           std::chrono::microseconds>(
                                           std::chrono::steady_clock::now() -
                                           transactions[i]->startTime)
                                           .count();
                        percentile.add(latency);
                    } else {
                        n_abort_lock.fetch_add(1);
                        protocol.abort(*transactions[i]);
                    }
                } else {
                    if (transactions[i]->raw) {
                        // auto &tmp_key = *static_cast<const
                        // evmc::bytes32*>(key); auto &tmp_val =
                        // *static_cast<const evmc::bytes32*>(value);
                        // LOG(INFO)<<"commit key: "<<silkworm::to_hex(tmp_key);
                        // LOG(INFO)<<"commit value:
                        // "<<silkworm::to_hex(tmp_val);

                        // LOG(INFO)<<"DEBUG";

                        // const std::vector<AriaFBRWKey> &readSet =
                        // transactions[i]->readSet; const
                        // std::vector<AriaFBRWKey> &writeSet =
                        // transactions[i]->writeSet;

                        // LOG(INFO)<<"writeset size: "<<writeSet.size();
                        // LOG(INFO)<<"readset size: "<<readSet.size();

                        // for (std::size_t i = 0u; i < writeSet.size(); i++) {
                        //   const AriaFBRWKey &writeKey = writeSet[i];
                        //   auto &tmp_key = *static_cast<const
                        //   evmc::bytes32*>(writeKey.get_key());
                        //   LOG(INFO)<<"raw write key:
                        //   "<<silkworm::to_hex(tmp_key);
                        // }

                        // for (std::size_t i = 0u; i < readSet.size(); i++) {
                        //   const AriaFBRWKey &readKey = readSet[i];
                        //   auto &tmp_key = *static_cast<const
                        //   evmc::bytes32*>(readKey.get_key()); LOG(INFO)<<"raw
                        //   read key: "<<silkworm::to_hex(tmp_key);
                        // }
                        LOG(INFO) << "ABORT LOCK";
                        n_abort_lock.fetch_add(1);
                        protocol.abort(*transactions[i]);
                    } else {
                        protocol.commit(*transactions[i]);
                        n_commit.fetch_add(1);
                        auto latency = std::chrono::duration_cast<
                                           std::chrono::microseconds>(
                                           std::chrono::steady_clock::now() -
                                           transactions[i]->startTime)
                                           .count();
                        percentile.add(latency);
                    }
                }
            }
        }
    }

    void run_calvin_transactions() {

        while (!get_lock_manager_bit(lock_manager_id) ||
               !transaction_queue.empty()) {

            if (transaction_queue.empty()) {
                // process_request();
                continue;
            }

            TransactionType *transaction = transaction_queue.front();
            bool ok = transaction_queue.pop();
            DCHECK(ok);
            auto result = transaction->execute(id);

            if (transaction->abort_flag) {
                localAbort(*transaction);
                n_abort_lock.fetch_add(1);
                // retry = true;

                // for spectrum add tx to queue again
                transaction->abort_flag = false;
                transaction_queue.push(transaction);
                continue;
            }
            // LOG(INFO)<<"executor "<<id<<": enter speculative_commit
            // ("<<transactions[i % transactions.size()]->id<<")";
            speculative_commit(*transaction);
            if (transaction->abort_flag) {
                localAbort(*transaction);
                n_abort_lock.fetch_add(1);
                // retry = true;

                transaction->abort_flag = false;
                transaction_queue.push(transaction);
                continue;
            }
            // LOG(INFO)<<"executor "<<id<<": enter finalCommit
            // ("<<transactions[i % transactions.size()]->id<<")";

            finalCommit(*transaction);
            if (transaction->abort_flag) {
                localAbort(*transaction);
                n_abort_lock.fetch_add(1);
                // retry = true;

                transaction->abort_flag = false;
                transaction_queue.push(transaction);
                continue;
            }
            // LOG(INFO)<<"executor "<<id<<": finish finalCommit
            // ("<<transactions[i % transactions.size()]->id<<")";

            n_commit.fetch_add(1);
            auto latency =
                std::chrono::duration_cast<std::chrono::microseconds>(
                    std::chrono::steady_clock::now() - transaction->startTime)
                    .count();
            percentile.add(latency);

            if (result == TransactionResult::READY_TO_COMMIT) {
                protocol.calvin_commit(*transaction, lock_manager_id,
                                       n_lock_manager, context.coordinator_num);
                auto latency =
                    std::chrono::duration_cast<std::chrono::microseconds>(
                        std::chrono::steady_clock::now() -
                        transaction->startTime)
                        .count();
                percentile.add(latency);
            } else if (result == TransactionResult::ABORT) {
                LOG(INFO) << "calvin_abort";
                protocol.calvin_abort(*transaction, lock_manager_id,
                                      n_lock_manager, context.coordinator_num);
            } else {
                CHECK(false)
                    << "abort no retry transaction should not be scheduled.";
            }
        }
    }

    void clear_metadata(TransactionType &transaction) {
        // assuming no blind write
        auto &readSet = transaction.readSet;
        for (auto i = 0u; i < readSet.size(); i++) {
            auto &readkey = readSet[i];
            if (readkey.get_local_index_read_bit()) {
                continue;
            }
            auto partitionID = readkey.get_partition_id();
            if (partitioner->has_master_partition(partitionID)) {
                if (readSet[i].get_tid() == nullptr) {
                    auto table = db.find_table(readSet[i].get_table_id(),
                                               readSet[i].get_partition_id());
                    std::atomic<uint64_t> &tid =
                        SpectrumHelper::get_metadata(table, readSet[i]);
                    readSet[i].set_tid(&tid);
                }
                readSet[i].get_tid()->store(0);
            }
        }
    }

    void analyze_transaction(TransactionType &transaction) {

        // assuming no blind write
        auto &readSet = transaction.readSet;
        // auto &active_coordinators = transaction.active_coordinators;
        // active_coordinators =
        //     std::vector<bool>(partitioner->total_coordinators(), false);

        // auto &n_active_coordinators = transaction.n_active_coordinators;

        for (auto i = 0u; i < readSet.size(); i++) {
            auto &readkey = readSet[i];
            if (readkey.get_local_index_read_bit()) {
                continue;
            }
            auto partitionID = readkey.get_partition_id();
            // if (readkey.get_write_lock_bit()) {
            //   active_coordinators[partitioner->master_coordinator(partitionID)]
            //   =
            //       true;
            // }
            if (partitioner->master_coordinator(partitionID) ==
                coordinator_id) {
                transaction.relevant = true;
            }
        }

        // n_active_coordinators = 0;
        // for (auto i = 0u; i < readSet.size(); i++) {
        //   if (active_coordinators[i])
        //     n_active_coordinators++;
        // }
    }

    // prepare calvin
    void prepare_calvin_input() {
        // if a transaction commit, continue
        // if a transaction is not relevant, continue,
        // otherwise, we analyse the read and write set.

        for (auto i = id; i < transactions.size(); i += context.worker_num) {
            // commit in aria
            if (transactions[i]->abort_lock == false)
                continue;
            if (transactions[i]->abort_no_retry)
                continue;
            // not relevant
            if (transactions[i]->relevant == false)
                continue;

            if (transactions[i]->run_in_aria == false) {
                LOG(INFO) << "HZC never";
                // read & write set are not ready
                bool abort = transactions[i]->abort_lock;
                transactions[i]->reset();
                transactions[i]->abort_lock = abort;
                // transactions[i]->setup_process_requests_in_prepare_phase();
                transactions[i]->execute(id);
            }

            clear_metadata(*transactions[i]);

            analyze_transaction(*transactions[i]);
            // setup handlers for execution
            // transactions[i]->setup_process_requests_in_fallback_phase(
            //     n_lock_manager, n_workers, context.coordinator_num);
            transactions[i]->execution_phase = true;
        }
    }

    void schedule_calvin_transactions() {
        // grant locks, once all locks are acquired, assign the transaction to
        // a worker thread in a round-robin manner.
        std::size_t request_id = 0;
        for (auto i = 0u; i < transactions.size(); i++) {
            // commit in aria
            if (transactions[i]->abort_lock == false) {
                continue;
            }
            // not relevant
            if (transactions[i]->relevant == false) {
                continue;
            }
            // do not grant locks to abort no retry transaction
            if (transactions[i]->abort_no_retry) {
                continue;
            }

            bool grant_lock = false;
            auto &readSet = transactions[i]->readSet;

            for (auto k = 0u; k < readSet.size(); k++) {
                auto &readKey = readSet[k];
                auto tableId = readKey.get_table_id();
                auto partitionId = readKey.get_partition_id();

                if (!partitioner->has_master_partition(partitionId)) {
                    continue;
                }

                auto table = db.find_table(tableId, partitionId);
                auto key = readKey.get_key();

                auto &tmp_key = *static_cast<const evmc::bytes32 *>(key);
                // auto &tmp_val = *static_cast<const evmc::bytes32*>(value);
                // LOG(INFO)<<"fallback key: "<<silkworm::to_hex(tmp_key);
                // LOG(INFO)<<"commit value: "<<silkworm::to_hex(tmp_val);

                if (readKey.get_local_index_read_bit()) {
                    continue;
                }

                if (SpectrumHelper::partition_id_to_lock_manager_id(
                        readKey.get_partition_id(), n_lock_manager,
                        context.coordinator_num) != lock_manager_id) {
                    continue;
                }

                grant_lock = true;
                std::atomic<uint64_t> &tid = *(readKey.get_tid());

                if (readKey.get_write_lock_bit()) {
                    SpectrumHelper::write_lock(tid);
                } else if (readKey.get_read_lock_bit()) {
                    SpectrumHelper::read_lock(tid);
                } else {
                    CHECK(false);
                }
            }
            if (grant_lock) {
                transactions[i]->readSet.clear();
                transactions[i]->writeSet.clear();
                auto worker = get_available_worker(request_id++);
                all_executors[worker]->transaction_queue.push(
                    transactions[i].get());
            }
            // only count once
            if (i % n_lock_manager == id) {
                n_commit.fetch_add(1);
            }
        }
        set_lock_manager_bit(id);
    }

    void set_lock_manager_bit(int id) {
        uint32_t old_value, new_value;
        do {
            old_value = lock_manager_status.load();
            DCHECK(((old_value >> id) & 1) == 0);
            new_value = old_value | (1 << id);
        } while (
            !lock_manager_status.compare_exchange_weak(old_value, new_value));
    }

    bool get_lock_manager_bit(int id) {
        return (lock_manager_status.load() >> id) & 1;
    }

    std::size_t get_available_worker(std::size_t request_id) {
        // assume there are n lock managers and m workers
        // 0, 1, .. n-1 are lock managers
        // n, n + 1, .., n + m -1 are workers

        // the first lock managers assign transactions to n, .. , n + m/n - 1

        auto start_worker_id = n_lock_manager + n_workers / n_lock_manager * id;
        auto len = n_workers / n_lock_manager;
        return request_id % len + start_worker_id;
    }

    void set_all_executors(const std::vector<SpectrumExecutor *> &executors) {
        all_executors = executors;
    }

    std::size_t get_partition_id() {

        std::size_t partition_id;

        CHECK(context.partition_num % context.coordinator_num == 0);

        auto partition_num_per_node =
            context.partition_num / context.coordinator_num;
        partition_id = random.uniform_dist(0, partition_num_per_node - 1) *
                           context.coordinator_num +
                       coordinator_id;
        CHECK(partitioner->has_master_partition(partition_id));
        return partition_id;
    }

    void setupHandlers(TransactionType &txn) {

        txn.readRequestHandler = [this, &txn](SpectrumRWKey &readKey,
                                              std::size_t tid,
                                              uint32_t key_offset) {
            auto table_id = readKey.get_table_id();
            auto partition_id = readKey.get_partition_id();
            const void *key = readKey.get_key();
            void *value = readKey.get_value();
            bool local_index_read = readKey.get_local_index_read_bit();

            bool local_read = false;

            if (this->partitioner->has_master_partition(partition_id)) {
                local_read = true;
            }

            ITable *table = db.find_table(table_id, partition_id);
            if (local_read || local_index_read) {
                // set tid meta_data
                auto row = table->search(key);
                SpectrumHelper::read(row, value, table->value_size());
            }
        };
    }

    void onExit() override {
        LOG(INFO) << "Worker " << id << " latency: " << percentile.nth(50)
                  << " us (50%) " << percentile.nth(75) << " us (75%) "
                  << percentile.nth(95) << " us (95%) " << percentile.nth(99)
                  << " us (99%).";
    }

  private:
    DatabaseType &db;
    const ContextType &context;
    std::vector<std::unique_ptr<TransactionType>> &transactions;
    // std::vector<std::size_st> &partition_ids;
    std::vector<StorageType> &storages;
    std::atomic<uint32_t> &epoch, &lock_manager_status, &worker_status,
        &total_abort;
    std::atomic<uint32_t> &n_complete_workers, &n_started_workers;
    std::unique_ptr<Partitioner> partitioner;
    WorkloadType workload;
    std::size_t n_lock_manager, n_workers;
    std::size_t lock_manager_id;
    bool init_transaction;
    RandomType random;
    ProtocolType protocol;
    std::unique_ptr<Delay> delay;
    Percentile<int64_t> percentile;

    LockfreeQueue<TransactionType *> transaction_queue;
    std::vector<SpectrumExecutor *> all_executors;

    std::atomic<uint32_t> &NEXT_TX;
};
} // namespace dcc