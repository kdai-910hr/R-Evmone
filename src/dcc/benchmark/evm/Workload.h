#pragma once

#include <dcc/benchmark/evm/Context.h>
#include <dcc/benchmark/evm/Database.h>
#include <dcc/benchmark/evm/Random.h>
#include <dcc/benchmark/evm/Storage.h>
#include <dcc/benchmark/evm/Transaction.h>
#include <dcc/core/Partitioner.h>

namespace dcc {

namespace evm {

template <class T> class Workload {
  public:
    using TransactionType = T;
    using DatabaseType = Database;
    using ContextType = Context;
    using RandomType = Random;
    using StorageType = Storage;

    Workload(std::size_t coordinator_id, DatabaseType &db, RandomType &random,
             Partitioner &partitioner)
        : coordinator_id(coordinator_id), db(db), random(random),
          partitioner(partitioner) {}

    std::unique_ptr<TransactionType>
    next_transaction(const ContextType &context, std::size_t partition_id,
                     StorageType &storage) {
        std::unique_ptr<TransactionType> p =
            std::make_unique<Invoke<TransactionType>>(
                coordinator_id, partition_id, db, context, random, partitioner,
                storage);
        return p;
    }

  private:
    std::size_t coordinator_id;
    DatabaseType &db;
    RandomType &random;
    Partitioner &partitioner;
};

} // namespace evm
} // namespace dcc
