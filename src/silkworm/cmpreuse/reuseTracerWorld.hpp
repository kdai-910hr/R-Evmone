#pragma once
#include <memory>

#include "evmc/evmc.hpp"
#include "reuseTracerTypes.hpp"

namespace silkworm {
struct Variable;

struct StateIDM {
  std::map<evmc::bytes32, uint32_t> mapping;
  bool mutable_{false};
};
struct TracerStateObject {
  TracerStateObject()
      : StateIDs(std::make_shared<StateIDM>()),
        StateIDMVar(nullptr),
        GuardedKeyVars(std::map<std::shared_ptr<Variable>, bool>()){};
  std::map<std::string, std::shared_ptr<Variable>> Storage;
  std::map<evmc::bytes32, std::shared_ptr<Variable>> CommittedState;
  bool HasNonConstKey{false};
  std::shared_ptr<StateIDM> StateIDs;
  std::shared_ptr<Variable> StateIDMVar;
  std::map<std::shared_ptr<Variable>, bool> GuardedKeyVars;
};

struct AddrIDM {
  std::map<evmc::address, uint32_t> mapping;
  bool mutable_{false};
};

struct TracerWorldState {
  std::map<evmc::address, std::shared_ptr<TracerStateObject>> WorldState;
  std::vector<std::map<evmc::address, std::shared_ptr<TracerStateObject>>>
      SnapshotInitialValues;
  bool HasNonConstAddr{false};
  std::shared_ptr<AddrIDM> AddrIDs;
  std::shared_ptr<Variable> AddrIDMVar;
  std::map<std::shared_ptr<Variable>, bool> GuardedAddrVars;
  TracerWorldState()
      : AddrIDs(std::make_shared<AddrIDM>()), AddrIDMVar(nullptr) {
    auto siv = std::vector<
        std::map<evmc::address, std::shared_ptr<TracerStateObject>>>(
        1, std::map<evmc::address, std::shared_ptr<TracerStateObject>>());
    SnapshotInitialValues = siv;
  }
  //
  uint Snapshot();
  void RevertToSnapshot(uint id);
  std::shared_ptr<Variable> TWLoad(std::string variant,
                                   std::vector<std::shared_ptr<Variable>> vars);
  void SetLoadValue(std::string variant, std::shared_ptr<Variable> output,
                    std::vector<std::shared_ptr<Variable>> vars);
  std::shared_ptr<Variable> loadAccount(evmc::address addr, std::string field);
  void setLoadAccountValue(evmc::address addr, std::string field,
                           std::shared_ptr<Variable> v);
  std::shared_ptr<Variable> loadState(evmc::address addr,
                                      std::shared_ptr<Variable> keyVar);
  void setLoadStateValue(evmc::address addr, std::shared_ptr<Variable> keyVar,
                         std::shared_ptr<Variable> v);
  std::shared_ptr<Variable> loadCommittedState(
      evmc::address addr, std::shared_ptr<Variable> keyVar);
  void setLoadCommittedStateValue(evmc::address addr,
                                  std::shared_ptr<Variable> keyVar,
                                  std::shared_ptr<Variable> v);
  void TWStore(std::string variant,
               std::vector<std::shared_ptr<Variable>> vars);
  void guardStateKey(evmc::bytes32 hashKey, std::shared_ptr<Variable> keyVar,
                     std::shared_ptr<Variable> valVar,
                     std::shared_ptr<TracerStateObject> so, bool isStore);
  void guardAddr(evmc::address addr, std::shared_ptr<Variable> addrVar);
};
}  // namespace silkworm