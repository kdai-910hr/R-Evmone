#pragma once

#include <dcc/core/Defs.h>
#include <dcc/core/Executor.h>
#include <dcc/core/Manager.h>

#include <dcc/benchmark/evm/Workload.h>
#include <dcc/benchmark/tpcc/Workload.h>
#include <dcc/benchmark/ycsb/Workload.h>

// #include <dcc/protocol/TwoPL/TwoPL.h>
// #include <dcc/protocol/TwoPL/TwoPLExecutor.h>

// #include <dcc/protocol/Calvin/Calvin.h>
// #include <dcc/protocol/Calvin/CalvinExecutor.h>
// #include <dcc/protocol/Calvin/CalvinManager.h>
// #include <dcc/protocol/Calvin/CalvinTransaction.h>

// #include <dcc/protocol/Bohm/Bohm.h>
// #include <dcc/protocol/Bohm/BohmExecutor.h>
// #include <dcc/protocol/Bohm/BohmManager.h>
// #include <dcc/protocol/Bohm/BohmTransaction.h>

// #include <dcc/protocol/Aria/Aria.h>
// #include <dcc/protocol/Aria/AriaExecutor.h>
// #include <dcc/protocol/Aria/AriaManager.h>
// #include <dcc/protocol/Aria/AriaTransaction.h>

// #include <dcc/protocol/AriaFB/AriaFB.h>
// #include <dcc/protocol/AriaFB/AriaFBExecutor.h>
// #include <dcc/protocol/AriaFB/AriaFBManager.h>
// #include <dcc/protocol/AriaFB/AriaFBTransaction.h>

// #include <dcc/protocol/Pwv/PwvExecutor.h>
// #include <dcc/protocol/Pwv/PwvManager.h>
// #include <dcc/protocol/Pwv/PwvTransaction.h>

// #include <dcc/protocol/Serial/Serial.h>
// #include <dcc/protocol/Serial/SerialExecutor.h>
// #include <dcc/protocol/Serial/SerialManager.h>
// #include <dcc/protocol/Serial/SerialTransaction.h>

// #include <dcc/protocol/Sparkle/SparkleExecutor.h>
// #include <dcc/protocol/Sparkle/SparkleManager.h>
// #include <dcc/protocol/Sparkle/SparkleTransaction.h>

#include <dcc/protocol/Serial/Serial.h>
#include <dcc/protocol/Serial/SerialExecutor.h>
#include <dcc/protocol/Serial/SerialManager.h>
#include <dcc/protocol/Serial/SerialTransaction.h>

#include <dcc/protocol/AriaFB/AriaFB.h>
#include <dcc/protocol/AriaFB/AriaFBExecutor.h>
#include <dcc/protocol/AriaFB/AriaFBManager.h>
#include <dcc/protocol/AriaFB/AriaFBTransaction.h>

#include <dcc/protocol/Sparkle/Sparkle.h>
#include <dcc/protocol/Sparkle/SparkleExecutor.h>
#include <dcc/protocol/Sparkle/SparkleManager.h>
#include <dcc/protocol/Sparkle/SparkleTransaction.h>

#include <dcc/protocol/Spectrum/Spectrum.h>
#include <dcc/protocol/Spectrum/SpectrumExecutor.h>
#include <dcc/protocol/Spectrum/SpectrumManager.h>
#include <dcc/protocol/Spectrum/SpectrumTransaction.h>

#include <glog/logging.h>
#include <unordered_set>

namespace dcc {

template <class Context> class InferType {};

template <> class InferType<dcc::tpcc::Context> {
  public:
    template <class T> using WorkloadType = dcc::tpcc::Workload<T>;
};

template <> class InferType<dcc::ycsb::Context> {
  public:
    template <class T> using WorkloadType = dcc::ycsb::Workload<T>;
};

template <> class InferType<dcc::evm::Context> {
  public:
    template <class T> using WorkloadType = dcc::evm::Workload<T>;
};

class WorkerFactory {

  public:
    template <class Database, class Context>
    static std::vector<std::shared_ptr<Worker>>
    create_workers(std::size_t coordinator_id, Database &db,
                   const Context &context, std::atomic<bool> &stop_flag) {
        // choose protocols to run
        // generate workers
        // std::unordered_set<std::string> protocols = {
        //     "TwoPL",       "Calvin",      "Bohm",         "Aria",
        //     "AriaFB",      "Pwv",         "Serial",       "Sparkle",
        //     "Serial", "AriaFB", "Sparkle", "Spectrum"};
        std::unordered_set<std::string> protocols = {"Serial", "AriaFB",
                                                     "Sparkle", "Spectrum"};
        CHECK(protocols.count(context.protocol) == 1);

        std::vector<std::shared_ptr<Worker>> workers;

        if (context.protocol == "Serial") {
            using TransactionType = dcc::SerialTransaction;
            using WorkloadType = typename InferType<
                Context>::template WorkloadType<TransactionType>;

            // create manager
            // std::atomic<bool> &stop_flag
            auto manager = std::make_shared<SerialManager<WorkloadType>>(
                coordinator_id, context.worker_num, db, context, stop_flag);

            // create worker
            workers.push_back(std::make_shared<SerialExecutor<WorkloadType>>(
                coordinator_id, 0, db, context, manager->transactions,
                manager->storages, manager->epoch, manager->worker_status,
                manager->total_abort, manager->n_completed_workers,
                manager->n_started_workers, stop_flag));

            workers.push_back(manager);
        } else if (context.protocol == "AriaFB") {
            using TransactionType = dcc::AriaFBTransaction;
            using WorkloadType = typename InferType<
                Context>::template WorkloadType<TransactionType>;

            // create manager

            auto manager = std::make_shared<AriaFBManager<WorkloadType>>(
                coordinator_id, context.worker_num, db, context, stop_flag);

            // create worker

            std::vector<AriaFBExecutor<WorkloadType> *> all_executors;

            for (auto i = 0u; i < context.worker_num; i++) {
                auto w = std::make_shared<AriaFBExecutor<WorkloadType>>(
                    coordinator_id, i, db, context, manager->transactions,
                    manager->storages, manager->epoch,
                    manager->lock_manager_status, manager->worker_status,
                    manager->total_abort, manager->n_completed_workers,
                    manager->n_started_workers);
                workers.push_back(w);
                manager->add_worker(w);
                all_executors.push_back(w.get());
            }

            // push manager to workers
            workers.push_back(manager);

            for (auto i = 0u; i < context.worker_num; i++) {
                static_cast<AriaFBExecutor<WorkloadType> *>(workers[i].get())
                    ->set_all_executors(all_executors);
            }
        } else if (context.protocol == "Sparkle") {
            using TransactionType = dcc::SparkleTransaction;
            using WorkloadType = typename InferType<
                Context>::template WorkloadType<TransactionType>;

            // create manager
            auto manager = std::make_shared<SparkleManager<WorkloadType>>(
                coordinator_id, context.worker_num, db, context, stop_flag);

            // create worker
            for (auto i = 0u; i < context.worker_num; i++) {
                workers.push_back(
                    std::make_shared<SparkleExecutor<WorkloadType>>(
                        coordinator_id, i, db, context, manager->transactions,
                        manager->storages, manager->epoch,
                        manager->worker_status, manager->total_abort,
                        manager->n_completed_workers,
                        manager->n_started_workers, stop_flag,
                        manager->NEXT_TX));
            }

            workers.push_back(manager);

        } else if (context.protocol == "Spectrum") {
            using TransactionType = dcc::SpectrumTransaction;
            using WorkloadType = typename InferType<
                Context>::template WorkloadType<TransactionType>;

            // create manager

            auto manager = std::make_shared<SpectrumManager<WorkloadType>>(
                coordinator_id, context.worker_num, db, context, stop_flag);

            // create worker

            std::vector<SpectrumExecutor<WorkloadType> *> all_executors;

            for (auto i = 0u; i < context.worker_num; i++) {
                auto w = std::make_shared<SpectrumExecutor<WorkloadType>>(
                    coordinator_id, i, db, context, manager->transactions,
                    manager->storages, manager->epoch,
                    manager->lock_manager_status, manager->worker_status,
                    manager->total_abort, manager->n_completed_workers,
                    manager->n_started_workers, manager->NEXT_TX);
                workers.push_back(w);
                manager->add_worker(w);
                all_executors.push_back(w.get());
            }

            // push manager to workers
            workers.push_back(manager);

            for (auto i = 0u; i < context.worker_num; i++) {
                static_cast<SpectrumExecutor<WorkloadType> *>(workers[i].get())
                    ->set_all_executors(all_executors);
            }
        } else {
            CHECK(false) << "protocol: " << context.protocol
                         << " is not supported.";
        }
        LOG(INFO) << "workers size: " << workers.size();
        // workers contain workers and manager
        return workers;
    }

    template <class Database, class Context>
    static void init_tables(std::size_t coordinator_id, Database &db,
                            const Context &context) {
        using TransactionType = dcc::SerialTransaction;
        using WorkloadType =
            typename InferType<Context>::template WorkloadType<TransactionType>;

        // create manager
        std::atomic<bool> stop_flag;
        auto manager = std::make_shared<SerialManager<WorkloadType>>(
            coordinator_id, context.worker_num, db, context, stop_flag);

        // create worker
        auto exec = std::make_shared<SerialExecutor<WorkloadType>>(
            coordinator_id, 0, db, context, manager->transactions,
            manager->storages, manager->epoch, manager->worker_status,
            manager->total_abort, manager->n_completed_workers,
            manager->n_started_workers, stop_flag);

        exec->init_tables();
    }
};
} // namespace dcc