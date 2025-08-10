#include "reuseTracerWorld.hpp"

#include <memory>
#include <sstream>

#include "evmc/evmc.hpp"
#include "silkworm/cmpreuse/reuseTracer.hpp"
#include "silkworm/cmpreuse/reuseTracerOpFuncs.hpp"

namespace silkworm {
uint TracerWorldState::Snapshot() {
  SnapshotInitialValues.emplace_back(
      std::map<evmc::address, std::shared_ptr<TracerStateObject>>());
  return static_cast<uint>(SnapshotInitialValues.size() - 1);
}
void TracerWorldState::RevertToSnapshot(uint id) {
  auto sLen = static_cast<uint>(SnapshotInitialValues.size());
  if (id == 0) {
    std::cout << "Error: Revert too much!" << std::endl;
    exit(-1);
  } else if (id >= sLen) {
    std::cout << "Error: Revert into the future!" << std::endl;
    exit(-1);
  }
  for (auto i = sLen - 1; i >= id; i--) {
    auto iv = SnapshotInitialValues[i];
    for (auto &it : iv) {
      for (auto &it_ : it.second->Storage) {
        WorldState[it.first]->Storage[it_.first] = it_.second;
      }
    }
  }
  SnapshotInitialValues.assign(SnapshotInitialValues.begin(),
                               SnapshotInitialValues.begin() + id);
}
std::shared_ptr<Variable> TracerWorldState::loadState(
    evmc::address addr, std::shared_ptr<Variable> keyVar) {
  auto key = keyVar->BHash();
  auto so = WorldState[addr];
  if (so != nullptr) {
    auto val = so->Storage[std::string(to_hex(key))];
    if (val != nullptr) {
      guardStateKey(key, keyVar, val, so, false);
    }
    return val;
  }
  return nullptr;
}
std::shared_ptr<Variable> TracerWorldState::loadCommittedState(
    evmc::address addr, std::shared_ptr<Variable> keyVar) {
  auto key = keyVar->BHash();
  auto so = WorldState[addr];
  if (so != nullptr) {
    if (!so->CommittedState.count(key)) return nullptr;
    auto val = so->CommittedState[key];
    if (val != nullptr) {
      guardStateKey(key, keyVar, val, so, false);
    }
    return val;
  }
  return nullptr;
}
std::shared_ptr<Variable> TracerWorldState::loadAccount(evmc::address addr,
                                                        std::string field) {
  auto so = WorldState[addr];
  if (so != nullptr) {
    return so->Storage[field];
  }
  return nullptr;
}
std::shared_ptr<Variable> TracerWorldState::TWLoad(
    std::string variant, std::vector<std::shared_ptr<Variable>> vars) {
  auto addr = vars[0]->BAddress();
  guardAddr(addr, vars[0]);
  if (variant == "CommittedState") return loadCommittedState(addr, vars[1]);
  if (variant == "State") return loadState(addr, vars[1]);
  return loadAccount(addr, variant);
}
void TracerWorldState::guardAddr(evmc::address addr,
                                 std::shared_ptr<Variable> addrVar) {
  if (GuardedAddrVars[addrVar])
    return;
  else
    GuardedAddrVars[addrVar] = true;
  if (HasNonConstAddr) {
    auto tmp = AddrIDMVar->GetAddrID(addrVar);
    auto ak = tmp->NGuard("account_addr", "stateDep");
    if (*std::any_cast<std::shared_ptr<uint32_t>>(ak) == 0) {
      AddrIDMVar = AddrIDMVar->SetAddrID(
          addrVar, addrVar->tracer->ConstVarWithName(
                       addrVar->id, "aID" + std::to_string(int(addrVar->id))));
    }
  } else {
    if (addrVar->IsConst()) {
      auto it = AddrIDs->mapping.find(addr);
      if (it == AddrIDs->mapping.end()) {
        AddrIDs->mapping[addr] = addrVar->id;
      }
    } else {
      // assert(AddrIDMVar == nullptr);
      AddrIDMVar = addrVar->tracer->ConstVarWithName(AddrIDs, "initAIDM");
      auto tmp = AddrIDMVar->GetAddrID(addrVar);
      auto ak = tmp->NGuard("account_addr", "stateDep");
      if (*std::any_cast<std::shared_ptr<uint32_t>>(ak) == 0) {
        AddrIDMVar = AddrIDMVar->SetAddrID(
            addrVar,
            addrVar->tracer->ConstVarWithName(
                addrVar->id, "aID" + std::to_string(int(addrVar->id))));
      }
      HasNonConstAddr = true;
    }
  }
}
void TracerWorldState::guardStateKey(evmc::bytes32 hashKey,
                                     std::shared_ptr<Variable> keyVar,
                                     std::shared_ptr<Variable> valVar,
                                     std::shared_ptr<TracerStateObject> so,
                                     bool isStore) {
  auto it = so->GuardedKeyVars.find(keyVar);
  if (it != so->GuardedKeyVars.end())
    return;
  else
    so->GuardedKeyVars[keyVar] = true;
  if (so->HasNonConstKey) {
    auto tmp = so->StateIDMVar->GetStateValueID(keyVar);
    auto gk = tmp->NGuard("state_key", "stateDep");
    if (*std::any_cast<std::shared_ptr<uint32_t>>(gk) == 0 || isStore) {
      if (isStore) {
        // assert(*std::any_cast<std::shared_ptr<uint32_t>>(gk) != 0);
      }
      so->StateIDMVar = so->StateIDMVar->SetStateValueID(
          keyVar, keyVar->tracer->ConstVarWithName(
                      valVar->id, "sID" + std::to_string(int(valVar->id))));
    }
  } else {
    if (keyVar->IsConst()) {
      auto it = so->StateIDs->mapping.find(hashKey);
      if (it == so->StateIDs->mapping.end() || isStore) {
        if (isStore) {
          // assert(it != so->StateIDs->mapping.end());
        }
        so->StateIDs->mapping[hashKey] = valVar->id;
      }
    } else {
      // assert(so->StateIDMVar == nullptr);
      so->StateIDMVar =
          keyVar->tracer->ConstVarWithName(so->StateIDs, "initSIDM");
      auto tmp = so->StateIDMVar->GetStateValueID(keyVar);
      auto gk = tmp->NGuard("state_key", "stateDep");
      if (*std::any_cast<std::shared_ptr<uint32_t>>(gk) == 0 || isStore) {
        if (isStore) {
          // assert(*std::any_cast<std::shared_ptr<uint32_t>>(gk) !=
          // 0);
        }
        so->StateIDMVar = so->StateIDMVar->SetStateValueID(
            keyVar, keyVar->tracer->ConstVarWithName(
                        valVar->id, "sID" + std::to_string(int(valVar->id))));
      }
      so->HasNonConstKey = true;
    }
  }
}
void TracerWorldState::TWStore(std::string variant,
                               std::vector<std::shared_ptr<Variable>> vars) {
  auto addr = vars[0]->BAddress();
  guardAddr(addr, vars[0]);
  std::string key = variant;
  auto v = vars[0]->tracer->Bool_true;
  if (key == "State") {
    key = std::string(to_hex(vars[1]->BHash()));
    v = vars[2];
  } else if (variant != "Suicide") {
    v = vars[1];
  }
  auto so = WorldState[addr];
  if (so == nullptr) {
    std::cout << "Error: Store before Load Object!" << std::endl;
    return;
    exit(-1);
  }

  auto prevV = so->Storage[key];
  if (prevV == nullptr) {
    if (variant == "State" || variant == "Balance" || variant == "Nonce") {
      std::cout << "Error: Store before Load Key!" << std::endl;
      exit(-1);
    }
  }
  so->Storage[key] = v;
  auto snap = SnapshotInitialValues[SnapshotInitialValues.size() - 1];
  auto po = snap[addr];
  if (po == nullptr) {
    po = std::make_shared<TracerStateObject>();
    snap[addr] = po;
  }
  if (po->Storage[key] == nullptr) {
    po->Storage[key] = prevV;
  }
  if (variant == "State") {
    // guardStateKey()
  }
}
void TracerWorldState::setLoadStateValue(evmc::address addr,
                                         std::shared_ptr<Variable> keyVar,
                                         std::shared_ptr<Variable> v) {
  auto key = keyVar->BHash();
  auto tmp = *_HashToUint256(std::make_shared<evmc::bytes32>(key));
  std::string key_ = to_hex(key);
  auto so = WorldState[addr];
  if (so == nullptr) {
    so = std::make_shared<TracerStateObject>();
    WorldState[addr] = so;
  }
  if (so->Storage[key_] != nullptr) {
    std::cout << "Error: Should never set load value twice!" << std::endl;
    exit(-1);
  }
  so->Storage[key_] = v;
  if (so->CommittedState[key] != nullptr) {
    std::cout << "Error: CommittedState and State not synced!" << std::endl;
    exit(-1);
  }
  so->CommittedState[key] = v;
  guardStateKey(key, keyVar, v, so, false);
}

void TracerWorldState::setLoadCommittedStateValue(
    evmc::address addr, std::shared_ptr<Variable> keyVar,
    std::shared_ptr<Variable> v) {
  auto key = keyVar->BHash();
  auto tmp = *_HashToUint256(std::make_shared<evmc::bytes32>(key));
  std::string key_ = "";
  std::stringstream ss;
  for (auto i = 0; i < 4; i++) {
    std::string s;
    ss << tmp[i];
    ss >> s;
    key_.append(s);
  }
  auto so = WorldState[addr];
  if (so == nullptr) {
    so = std::make_shared<TracerStateObject>();
    WorldState[addr] = so;
  }
  if (so->CommittedState[key] != nullptr) {
    std::cout << "Error: Should never set load committedState twice!"
              << std::endl;
    exit(-1);
  }
  so->CommittedState[key] = v;
  if (so->Storage[key_] == nullptr) {
    so->Storage[key_] = v;
  }
  guardStateKey(key, keyVar, v, so, false);
}
void TracerWorldState::setLoadAccountValue(evmc::address addr,
                                           std::string field,
                                           std::shared_ptr<Variable> v) {
  auto so = WorldState[addr];
  if (so == nullptr) {
    so = std::make_shared<TracerStateObject>();
    WorldState[addr] = so;
  }
  if (so->Storage[field] != nullptr) {
    std::cout << "Error: should never set load value twice!" << std::endl;
    exit(-1);
  }
  so->Storage[field] = v;
}
void TracerWorldState::SetLoadValue(
    std::string variant, std::shared_ptr<Variable> output,
    std::vector<std::shared_ptr<Variable>> vars) {
  auto addr = vars[0]->BAddress();
  guardAddr(addr, vars[0]);
  if (variant == "State") {
    setLoadStateValue(addr, vars[1], output);
    return;
  }
  if (variant == "CommittedState") {
    setLoadCommittedStateValue(addr, vars[1], output);
    return;
  }
  setLoadAccountValue(addr, variant, output);
}
}  // namespace silkworm