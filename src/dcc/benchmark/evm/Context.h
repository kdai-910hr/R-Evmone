#pragma once

#include <dcc/core/Context.h>

#include <glog/logging.h>

namespace dcc {
namespace evm {

class Context : public dcc::Context {
public:

public:
  int readWriteRatio = 0;            // out of 100
  int readOnlyTransaction = 0;       //  out of 100
  int crossPartitionProbability = 0; // out of 100

  std::size_t keysPerTransaction = 10;
  std::size_t keysPerPartition = 200000;

  bool isUniform = true;
  bool two_partitions = false;
  bool global_key_space = false;

};
} // namespace evm
} // namespace dcc  
