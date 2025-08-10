#include "traceTrie.hpp"

#include <cstdint>
#include <intx/intx.hpp>
#include <iostream>
#include <memory>
#include <new>
#include <regex>
#include <string>

#include "evmc/evmc.hpp"
#include "silkworm/cmpreuse/cmptypes/tracerTypes.hpp"
#include "silkworm/cmpreuse/cmptypes/types.hpp"
#include "silkworm/cmpreuse/reuseTracer.hpp"
#include "silkworm/cmpreuse/reuseTracerOpFuncs.hpp"
#include "silkworm/cmpreuse/reuseTracerTypes.hpp"
#include "silkworm/common/base.hpp"
#include "silkworm/types/transaction.hpp"

namespace silkworm {
std::vector<std::shared_ptr<Statement>> reversedStatements(
    std::vector<std::shared_ptr<Statement>> inputs) {
  auto outputs = inputs;
  reverse(outputs.begin(), outputs.end());
  return outputs;
}
std::vector<std::shared_ptr<Statement>> ExecutePass(
    PassFunc pass, std::vector<std::shared_ptr<Statement>> stats) {
  return pass(stats);
}
std::vector<std::shared_ptr<Statement>> EliminatedRevertedStore(
    std::vector<std::shared_ptr<Statement>> inputs) {
  auto outputs = std::vector<std::shared_ptr<Statement>>();
  for (auto input : inputs) {
    if (input->Reverted && input->op->isStoreOp) continue;
    outputs.push_back(input);
  }
  return outputs;
}
std::vector<std::shared_ptr<Statement>> EliminatedRedundantStore(
    std::vector<std::shared_ptr<Statement>> inputs) {
  auto outputs = std::vector<std::shared_ptr<Statement>>();
  auto stored = std::map<evmc::address,
                         std::map<std::string, std::shared_ptr<Statement>>>();
  inputs = reversedStatements(inputs);
  for (auto input : inputs) {
    if (!input->op->isStoreOp || input->op->IsLog() || input->op->IsVirtual()) {
      outputs.push_back(input);
      continue;
    }
    if (input->op == OP_StoreEmpty || input->op == OP_StoreExist ||
        input->op == OP_StoreCodeHash || input->op == OP_StoreCodeSize) {
      continue;
    }
    auto accountAddr = input->inputs[0]->BAddress();
    std::string key;
    if (input->op->IsStates()) {
      key = to_hex(ByteView(input->inputs[1]->BHash()), true);
    } else
      key = input->op->config.variant;
    auto lastS = stored[accountAddr].find(key);
    if (lastS == stored[accountAddr].end()) {
      outputs.push_back(input);
      stored[accountAddr][key] = input;
    }
  }
  return reversedStatements(outputs);
}
std::vector<std::shared_ptr<Statement>> EliminatedSuicidedStore(
    std::vector<std::shared_ptr<Statement>> inputs_) {
  auto outputs = std::vector<std::shared_ptr<Statement>>();
  auto suicided = std::map<evmc::address, bool>();
  auto stored = std::map<evmc::address, bool>();
  inputs_ = reversedStatements(inputs_);
  for (auto input : inputs_) {
    if (!input->op->isStoreOp || input->op->IsLog() || input->op->IsVirtual()) {
      outputs.push_back(input);
      continue;
    }
    auto addr = input->inputs[0]->BAddress();
    if (input->op == OP_StoreSuicide) {
      outputs.push_back(input);
      if (stored[addr]) {
        std::cout << "Error: Store after suicide "
                  << to_hex(ByteView(addr), true) << std::endl;
        exit(-1);
      }
      if (suicided[addr]) {
        std::cout << "Errot: Suicided twice " << to_hex(ByteView(addr), true)
                  << std::endl;
        exit(-1);
      }
      suicided[addr] = true;
    }
    stored[addr] = true;
    if (!suicided[addr]) {
      outputs.push_back(input);
    }
  }
  return reversedStatements(outputs);
}
std::vector<std::shared_ptr<Statement>> EliminatedUnusedStore(
    std::vector<std::shared_ptr<Statement>> inputs_) {
  auto outputs = std::vector<std::shared_ptr<Statement>>();
  auto used = std::map<uint32_t, bool>();
  inputs_ = reversedStatements(inputs_);
  auto appendOut = [&](std::shared_ptr<Statement> st) {
    outputs.push_back(st);
    for (auto input : st->inputs) {
      used[input->id] = true;
    }
  };
  for (auto input : inputs_) {
    if (input->op->isStoreOp || input->op->IsGuard()) {
      appendOut(input);
    } else {
      if (used[input->output->id]) {
        appendOut(input);
      }
    }
  }
  return reversedStatements(outputs);
}
std::vector<std::shared_ptr<Statement>> PushAllStoresToBottom(
    std::vector<std::shared_ptr<Statement>> inputs_) {
  auto outputs = std::vector<std::shared_ptr<Statement>>();
  auto stores = std::vector<std::shared_ptr<Statement>>();
  auto logs = std::vector<std::shared_ptr<Statement>>();
  for (auto input : inputs_) {
    if (input->op->IsLog()) {
      logs.push_back(input);
    } else if (input->op->isStoreOp) {
      stores.push_back(input);
    } else {
      outputs.push_back(input);
    }
  }
  outputs.insert(outputs.end(), logs.begin(), logs.end());
  outputs.insert(outputs.end(), stores.begin(), stores.end());
  return outputs;
}
std::vector<std::shared_ptr<Statement>> PushLoadReadComputationDownToFirstUse(
    std::vector<std::shared_ptr<Statement>> inputs_) {
  auto outputs = std::vector<std::shared_ptr<Statement>>();
  auto storeSts = std::vector<std::shared_ptr<Statement>>();
  auto originSts = std::map<uint32_t, std::shared_ptr<Statement>>();
  auto appended = std::map<uint32_t, bool>();
  std::function<void(std::shared_ptr<Statement>)> foo =
      [&](std::shared_ptr<Statement> st) {
        if (st->output != nullptr) {
          if (appended[st->output->id]) return;
        }
        for (auto input : st->inputs) {
          if (!(input->IsConst())) {
            foo(originSts[input->id]);
          }
        }

        if (st->op->isStoreOp) {
          storeSts.push_back(st);
        } else
          outputs.push_back(st);
        if (st->output) appended[st->output->id] = true;
      };
  for (auto input : inputs_) {
    if (input->op->isStoreOp || input->op->IsGuard()) {
      foo(input);
    }
    if (input->output) {
      originSts[input->output->id] = input;
    }
  }
  outputs.insert(outputs.end(), storeSts.begin(), storeSts.end());
  return outputs;
}
void GetLRSL(std::vector<std::shared_ptr<Statement>> stats, uint &loadCount,
             uint &readCount, uint &storeCount, uint &logCount) {
  loadCount = 0;
  readCount = 0;
  storeCount = 0;
  logCount = 0;
  for (auto s : stats) {
    if (s->op->isLoadOp && s->op != OP_LoadCode) {
      loadCount++;
    }
    if (s->op->isReadOp) {
      readCount++;
    }
    if (s->op->isStoreOp && !s->op->IsVirtual()) {
      if (s->op->IsLog()) {
        logCount++;
      } else {
        storeCount++;
      }
    }
  }
}

bool IsSuperSetOf(std::vector<uint> v, std::vector<uint> other) {
  if (v.size() < other.size()) return false;
  size_t index = 0;
  for (size_t i = 0; i < v.size() && index < other.size(); i++) {
    if (v.at(i) < other.at(i))
      continue;
    else if (v.at(i) == other.at(index))
      index++;
    else
      return false;
  }
  return index == other.size();
}
bool Equals(std::vector<uint> v, std::vector<uint> other) {
  if (v.size() != other.size()) return false;
  return IsSuperSetOf(v, other);
}

bool DEBUG_TRACER = true;
void AssertIncreasingDep(std::vector<uint> v) {
  if (DEBUG_TRACER) {
    for (size_t i = 1; i < v.size(); i++) {
      assert(v.at(i - 1) < v.at(i));
    }
  }
}

void MergeInputDependenciesWithPreallocation(
    std::vector<uint> &ret, std::vector<std::vector<uint>> deps) {
  if (deps.size() == 0) return;
  auto totalCnt = 0;
  for (auto i : deps) {
    AssertIncreasingDep(i);
    totalCnt += i.size();
  }
  while (totalCnt) {
    auto minDep = -1;
    auto minVId = UINT_MAX;
    for (size_t i = 0; i < deps.size(); i++) {
      if (deps[i].size() > 0) {
        if (deps[i][0] < minVId) {
          minVId = deps[i][0];
          minDep = i;
        }
      }
    }
    assert(minDep != -1 && minVId != UINT_MAX);
    auto lenRet = ret.size();
    if (!lenRet)
      ret.push_back(minVId);
    else {
      assert(ret[lenRet - 1] <= minVId);
      if (ret[lenRet - 1] < minVId) ret.push_back(minVId);
    }
    deps[minDep].erase(deps[minDep].begin());
    totalCnt--;
  }
  AssertIncreasingDep(ret);
}
std::vector<uint> MergeInputDependencies(std::vector<std::vector<uint>> deps) {
  auto ret = std::vector<uint>();
  MergeInputDependenciesWithPreallocation(ret, deps);
  return ret;
}
void SetDiffWithPreallocation(std::vector<uint> v, std::vector<uint> other,
                              std::vector<uint> &ret) {
  AssertIncreasingDep(v);
  AssertIncreasingDep(other);
  auto depSize = v.size();
  auto otherSize = other.size();
  size_t depIndex = 0;
  size_t otherIndex = 0;
  while (depIndex < depSize && otherIndex < otherSize) {
    auto d1 = v.at(depIndex);
    auto d2 = other[otherIndex];
    if (d1 < d2) {
      ret.push_back(d1);
      depIndex++;
    } else if (d1 == d2) {
      depIndex++;
      otherIndex++;
    } else
      otherIndex++;
  }
  while (depIndex < depSize) ret.push_back(v.at(depIndex));
  AssertIncreasingDep(ret);
}
std::vector<uint> SetDiff(std::vector<uint> v, std::vector<uint> other) {
  auto ret = std::vector<uint>();
  SetDiffWithPreallocation(v, other, ret);
  return ret;
}
void AllocateVirtualRegisterForNonConstVariables(
    std::vector<std::shared_ptr<Statement>> stats,
    std::map<uint32_t, uint> &registerMapping, uint &highestIndex) {
  highestIndex = uint(0);
  for (auto s : stats) {
    for (auto input : s->inputs) {
      if (!input->IsConst()) {
        if (!registerMapping.count(input->id)) {
          std::cout << "Error: Have not been assigned before use!" << std::endl;
          exit(-1);
        }
      }
    }
    if (s->output && !s->output->IsConst()) {
      auto vid = s->output->id;
      if (registerMapping.count(vid)) {
        std::cout << "Error: Assign output twice!" << std::endl;
        exit(-1);
      } else {
        registerMapping[vid] = ++highestIndex;
        if (highestIndex == 5) {
          std::cout << "vid: 5\nname: " << s->op->name << std::endl;
          std::cout << "value: "
                    << std::any_cast<std::shared_ptr<MultiTypedValue>>(
                           s->output->val)
                           ->GetCacheKey()
                    << std::endl;
        }
      }
    }
  }
}

// STrace
STrace::STrace(std::vector<std::shared_ptr<Statement>> stats_,
               std::shared_ptr<SpecializationStats> specializationStats_) {
  specializationStats = specializationStats_;
  auto beforeEliminatedStoreStateCount = stats_.size();
  stats_ = ExecutePass(EliminatedRevertedStore, stats_);
  stats_ = ExecutePass(EliminatedRedundantStore, stats_);
  stats_ = ExecutePass(EliminatedSuicidedStore, stats_);
  specializationStats->EliminatedStateOpCount +=
      beforeEliminatedStoreStateCount - stats_.size();
  CrosscheckStats = stats_;
  specializationStats->EliminatedUnusedOpCount = stats_.size();
  stats_ = ExecutePass(EliminatedUnusedStore, stats_);
  specializationStats->EliminatedUnusedOpCount -= stats_.size();
  stats_ = ExecutePass(PushAllStoresToBottom, stats_);
  stats_ = ExecutePass(PushLoadReadComputationDownToFirstUse, stats_);
  Stats = stats_;
  MeasureSpecializationStats();
  AllocateVirtualRegisterForNonConstVariables(Stats, RAlloc, RegisterFileSize);
  ComputeDepAndJumpInfo();
}
void STrace::MeasureSpecializationStats() {
  auto lastGuardIndex = 0;
  auto fastPathUsedVar = std::map<uint32_t, bool>();
  auto stats = reversedStatements(Stats);
  auto index = 0;
  for (auto s : stats) {
    if (s->IsGasOp) {
      specializationStats->GeneratedGasOpCount++;
    } else if (s->op->IsStateDependencyOp()) {
      specializationStats->GeneratedStateDependencyOpCount++;
    }
    if (s->op->IsGuard() && lastGuardIndex != -1) {
      lastGuardIndex = Stats.size() - index - 1;
    }
    if (lastGuardIndex != -1) {
      for (auto input : s->inputs) {
        fastPathUsedVar[input->id] = true;
      }
    } else {
      if (s->output) {
        if (fastPathUsedVar[s->output->id]) {
          specializationStats->FastPathConstraintCommonNodeCount++;
          for (auto input : s->inputs) {
            fastPathUsedVar[input->id] = true;
          }
        }
      }
    }
    index++;
  }
  specializationStats->ConstraintNodeCount = lastGuardIndex + 1;
  specializationStats->FastPathNodeCount = Stats.size() - lastGuardIndex - 1;
}
std::shared_ptr<STrace> STrace::ShallowCopyAndExtendTrace(
    std::shared_ptr<STrace> st) {
  return std::make_shared<STrace>(*st);
}
void STrace::CalculateInputDependencies() {
  auto variableInputFieldDependencies = std::map<uint32_t, std::vector<uint>>();
  auto sNodeInputFieldDependencies = std::map<uint, std::vector<uint>>();
  auto variableInputAccountDependencies =
      std::map<uint32_t, std::vector<uint>>();
  auto sNodeInputAccountDependencies = std::map<uint, std::vector<uint>>();

  auto rLNodeIndices = std::vector<uint>();
  auto rLNodeSet = std::map<uint, bool>();
  auto aNodeIndices = std::vector<uint>();
  auto aNodeSet = std::map<uint, bool>();
  auto aNodeIndexToAccountIndex = std::map<uint, uint>();
  auto tLNodeIndices = std::vector<uint>();
  auto tLNodeSet = std::map<uint, bool>();
  auto addrToAccountId = std::map<evmc::address, uint>();
  auto accountIdToAddrOrRId = std::map<uint, std::any>();
  auto rLNodeToAccountIndex = std::map<uint, uint>();
  auto rLNodeToFieldIndex = std::map<uint, uint>();
  auto fieldIndexToRLNodeIndex = std::map<uint, uint>();

  auto storeAccountIndexToStoreFieldDependencies =
      std::map<uint, std::vector<uint>>();
  auto storeAccountIndexToStoreAccountDependencies =
      std::map<uint, std::vector<uint>>();
  auto storeAccountIndexToStoreVarRegisterIndices =
      std::map<uint, std::vector<uint>>();
  auto storeAccountIndices = std::vector<uint>();
  auto storeAccountProcessed = std::map<uint, bool>();
  auto storeNodeIndexToStoreAccountIndex = std::map<uint, uint>();

  auto index = 0;
  for (auto s : Stats) {
    if (s->op->isStoreOp) {
      if (FirstStoreNodeIndex == 0) {
        assert(index > 0);
        FirstStoreNodeIndex = uint(index);
      }
      if (!s->op->IsLog() && !s->op->IsVirtual()) {
        auto addr = s->inputs[0]->BAddress();
        auto addrAccountIndex = addrToAccountId[addr];
        assert(addrAccountIndex > 0);
        storeNodeIndexToStoreAccountIndex[uint(index)] = addrAccountIndex;
        if (!storeAccountProcessed[addrAccountIndex]) {
          storeAccountProcessed[addrAccountIndex] = true;
          StoreAccountIndices.push_back(addrAccountIndex);
        }
        for (auto input : s->inputs) {
          if (input->IsConst()) continue;
          auto valueVarID = input->id;
          auto storeVarIds =
              storeAccountIndexToStoreVarRegisterIndices[addrAccountIndex];
          storeAccountIndexToStoreVarRegisterIndices[addrAccountIndex] =
              storeVarIds;

          assert(variableInputAccountDependencies.count(valueVarID));
          auto varFieldDependencies =
              variableInputAccountDependencies[valueVarID];
          auto fDeps =
              storeAccountIndexToStoreFieldDependencies[addrAccountIndex];
          fDeps = MergeInputDependencies({fDeps, varFieldDependencies});
          storeAccountIndexToStoreFieldDependencies[addrAccountIndex] = fDeps;

          assert(variableInputAccountDependencies.count(valueVarID));
          auto valAccountDependencies =
              variableInputAccountDependencies[valueVarID];
          auto aDeps =
              storeAccountIndexToStoreAccountDependencies[addrAccountIndex];
          aDeps = MergeInputDependencies({aDeps, valAccountDependencies});
          storeAccountIndexToStoreAccountDependencies[addrAccountIndex] = aDeps;
        }
      }
      continue;
    }
    auto nodeIndex = uint(index);
    auto vid = s->output->id;
    assert(variableInputFieldDependencies.count(vid));
    if (s->op->isLoadOp || s->op->isReadOp) {
      rLNodeIndices.push_back(nodeIndex);
      rLNodeSet[nodeIndex] = true;
      auto fieldIndex = uint(rLNodeIndices.size());
      rLNodeToFieldIndex[nodeIndex] = fieldIndex;
      fieldIndexToRLNodeIndex[fieldIndex] = nodeIndex;

      auto isAnode = false;
      auto aIndex = uint(aNodeIndices.size()) + 1;
      if (s->op->isReadOp)
        isAnode = true;
      else {
        auto addr = s->inputs[0]->BAddress();
        if (addrToAccountId.count(addr))
          aIndex = addrToAccountId[addr];
        else {
          isAnode = true;
          addrToAccountId[addr] = aIndex;
          if (s->inputs[0]->IsConst())
            accountIdToAddrOrRId[aIndex] = addr;
          else {
            auto rid = RAlloc[s->inputs[0]->id];
            assert(rid != 0);
            accountIdToAddrOrRId[aIndex] = rid;
          }
        }
      }
      rLNodeToAccountIndex[nodeIndex] = aIndex;
      if (isAnode) {
        aNodeIndices.push_back(nodeIndex);
        aNodeSet[nodeIndex] = true;
        aNodeIndexToAccountIndex[nodeIndex] = aIndex;
      } else if (s->op->isLoadOp) {
        auto istLNode = false;
        assert(rLNodeIndices.size() >= 2);
        auto prevIndex = rLNodeIndices[rLNodeIndices.size() - 2];
        auto prevS = Stats[prevIndex];
        if (prevS->op->isReadOp)
          istLNode = true;
        else {
          auto addr = s->inputs[0]->BAddress();
          auto prevAddr = prevS->inputs[0]->BAddress();
          istLNode = addr != prevAddr;
        }
        if (istLNode) {
          tLNodeIndices.push_back(nodeIndex);
          tLNodeSet[nodeIndex] = true;
        }
      }
      assert(rLNodeToFieldIndex.count(nodeIndex));
      auto filedIndex = rLNodeToFieldIndex[nodeIndex];
      auto inputFieldDependency = std::vector<uint>({});
      auto inputAccountDependency = std::vector<uint>({});
      auto i = 0;
      for (auto input : s->inputs) {
        if (s->op->isLoadOp && i == 0) {
          i++;
          continue;
        }
        if (input->IsConst()) {
          i++;
          continue;
        }
        inputFieldDependency = MergeInputDependencies(
            {variableInputFieldDependencies[input->id], inputFieldDependency});
        assert(inputFieldDependency.size());
        inputAccountDependency =
            MergeInputDependencies({variableInputAccountDependencies[input->id],
                                    inputAccountDependency});
        assert(inputAccountDependency.size());
        i++;
      }
      variableInputFieldDependencies[nodeIndex] =
          std::vector<uint>({filedIndex});
      sNodeInputFieldDependencies[nodeIndex] = inputFieldDependency;
      auto aDeps = MergeInputDependencies(
          {inputAccountDependency, std::vector<uint>({aIndex})});
      variableInputAccountDependencies[vid] = aDeps;
      SNodeInputAccountDependencies[nodeIndex] = aDeps;
    } else {
      auto inputFieldDeps = std::vector<std::vector<uint>>({});
      auto inputAccountDeps = std::vector<std::vector<uint>>({});
      for (auto input : s->inputs) {
        if (!input->IsConst()) {
          assert(variableInputFieldDependencies.count(input->id));
          inputFieldDeps.push_back(variableInputFieldDependencies[input->id]);
          assert(variableInputAccountDependencies.count(input->id));
          inputAccountDeps.push_back(
              variableInputAccountDependencies[input->id]);
        }
      }
      assert(inputFieldDeps.size());
      auto outputFieldDep = MergeInputDependencies(inputFieldDeps);
      auto outputAccountDep = MergeInputDependencies(inputAccountDeps);
      if (s->op->IsGuard()) {
        assert(!s->output->IsConst());
        variableInputFieldDependencies[vid] = outputFieldDep;
        variableInputAccountDependencies[vid] = outputAccountDep;
      }
      sNodeInputFieldDependencies[nodeIndex] = outputFieldDep;
      sNodeInputAccountDependencies[nodeIndex] = outputAccountDep;
    }
    index++;
  }
  VariableInputFieldDependencies = variableInputFieldDependencies;
  SNodeInputFieldDependencies = sNodeInputFieldDependencies;
  VariableInputAccountDependencies = variableInputAccountDependencies;
  SNodeInputAccountDependencies = sNodeInputAccountDependencies;
  RLNodeIndices = rLNodeIndices;
  RLNodeSet = rLNodeSet;
  ANodeIndices = aNodeIndices;
  ANodeSet = aNodeSet;
  ANodeIndexToAccountIndex = aNodeIndexToAccountIndex;
  RLNodeIndexToAccountIndex = rLNodeToAccountIndex;
  RLNodeIndexToFieldIndex = rLNodeToFieldIndex;
  FieldIndexToRLNodeIndex = fieldIndexToRLNodeIndex;
  TLNodeIndices = tLNodeIndices;
  TLNodeSet = tLNodeSet;
  AccountIndexToAddressOrRId = accountIdToAddrOrRId;
  StoreAccountIndexToStoreFieldDependencies =
      storeAccountIndexToStoreFieldDependencies;
  StoreAccountIndexToStoreAccountDependencies =
      storeAccountIndexToStoreAccountDependencies;
  StoreAccountIndexToStoreVarRegisterIndices =
      storeAccountIndexToStoreVarRegisterIndices;
  StoreNodeIndexToStoreAccountIndex = storeNodeIndexToStoreAccountIndex;
}
void STrace::FindOutJumpStartingPoints() {
  auto aNodeSet = ANodeSet;
  auto jSPIndices = std::vector<uint>();
  auto jSPSet = std::map<uint, bool>();
  auto index = 0;
  for (auto s : Stats) {
    if (s->op->isStoreOp) break;
    auto nodeIndex = uint(index);
    auto isJSP = false;
    if (s->op->isReadOp || s->op->isLoadOp) {
      if (aNodeSet[nodeIndex]) {
        index++;
        continue;
      }
      isJSP = true;
    } else {
      assert(nodeIndex > 0);
      auto prevIndex = nodeIndex - 1;
      auto prevS = Stats[prevIndex];
      if (aNodeSet[prevIndex] || prevS->op->isLoadOp) {
        isJSP = true;
      } else {
        auto currentDep = SNodeInputFieldDependencies[nodeIndex];
        auto prevDep = SNodeInputFieldDependencies[prevIndex];
        if (!IsSuperSetOf(currentDep, prevDep)) isJSP = true;
      }
    }
    if (isJSP) {
      jSPIndices.push_back(nodeIndex);
      jSPSet[nodeIndex] = true;
    }
    index++;
  }
  JSPIndices = jSPIndices;
  JSPSet = jSPSet;
}
void STrace::ComputeDepAndJumpInfo() {
  if (computed) return;
  computed = true;
  CalculateInputDependencies();
  FindOutJumpStartingPoints();
}
std::shared_ptr<RWRecord> STrace::GenerateRWRecord(
    IntraBlockState &db, std::shared_ptr<RegisterFile> registers) {
  auto rwHook = std::make_shared<rwRecorderImpl>(db);
  for (auto nIndex : RLNodeIndices) {
    auto s = Stats[nIndex];
    if (s->op->isReadOp) {
      auto variant = s->op->config.variant;
      if (variant == "Coinbase")
        rwHook->UpdateRHeader(
            Coinbase,
            GetStatementOutputMultiTypeVal(s, registers, RAlloc)->GetAddress());
      else if (variant == "Timestamp")
        rwHook->UpdateRHeader(
            Timestamp,
            GetStatementOutputMultiTypeVal(s, registers, RAlloc)->GetUint256());
      else if (variant == "Number")
        rwHook->UpdateRHeader(
            Number,
            GetStatementOutputMultiTypeVal(s, registers, RAlloc)->GetUint256());
      else if (variant == "Difficulty")
        rwHook->UpdateRHeader(
            Difficulty,
            GetStatementOutputMultiTypeVal(s, registers, RAlloc)->GetUint256());
      else if (variant == "GasLimit")
        rwHook->UpdateRHeader(
            GasLimit,
            GetStatementOutputMultiTypeVal(s, registers, RAlloc)->GetUint256());
      else if (variant == "BlockHash") {
        auto bNum = (*(GetStatementInputMultiTypeVal(s, 0, registers, RAlloc)
                           ->GetUint256()))[0];
        auto bHash =
            GetStatementOutputMultiTypeVal(s, registers, RAlloc)->GetHash();
        rwHook->UpdateRBlockhash(bNum, bHash);
      } else if (variant == "GetDataUint256") {
        // pass
      } else {
        std::cout << "Error: Unknown fRead variant." << std::endl;
        exit(-1);
      }
    } else if (s->op->isLoadOp) {
      auto addr =
          GetStatementInputMultiTypeVal(s, 0, registers, RAlloc)->GetAddress();
      auto val = GetStatementOutputVal(s, registers, RAlloc);
      auto variant = s->op->config.variant;
      if (variant == "Nonce")
        rwHook->UpdateRAccount(addr, Nonce, val);
      else if (variant == "Balance")
        rwHook->UpdateRAccount(addr, Balance, val);
      else if (variant == "Exist")
        rwHook->UpdateRAccount(addr, Exist, val);
      else if (variant == "Empty")
        rwHook->UpdateRAccount(addr, Empty, val);
      else if (variant == "CodeHash")
        rwHook->UpdateRAccount(addr, CodeHash, val);
      else if (variant == "State") {
        auto key =
            GetStatementInputMultiTypeVal(s, 1, registers, RAlloc)->GetHash();
        rwHook->UpdateRStorage(
            addr, Storage, key,
            std::any_cast<std::shared_ptr<MultiTypedValue>>(val)->GetHash());
      } else if (variant == "CommittedState") {
        auto key =
            GetStatementInputMultiTypeVal(s, 1, registers, RAlloc)->GetHash();
        rwHook->UpdateRStorage(
            addr, CommittedStorage, key,
            std::any_cast<std::shared_ptr<MultiTypedValue>>(val)->GetHash());
      } else {
        std::cout << "Error: Known fLoad variant!" << std::endl;
        exit(-1);
      }
    } else {
      std::cout << "Error: Not RL nodes!" << std::endl;
      exit(-1);
    }
  }
  auto failed = false;
  for (auto sIndex = FirstStoreNodeIndex; sIndex < uint(Stats.size());
       sIndex++) {
    auto s = Stats[sIndex];
    if (s->op->IsLog()) continue;
    if (s->op->IsVirtual()) {
      if (s->op->config.variant == "Failed") {
        failed = *std::any_cast<std::shared_ptr<bool>>(
            GetStatementInputVal(s, 0, registers, RAlloc));
      }
      continue;
    }
    auto addr =
        GetStatementInputMultiTypeVal(s, 0, registers, RAlloc)->GetAddress();
    auto variant = s->op->config.variant;
    if (variant == "Nonce") {
      auto val = GetStatementInputVal(s, 1, registers, RAlloc);
      rwHook->UpdateWField(addr, Nonce, val);
    } else if (variant == "Balance") {
      auto val =
          GetStatementInputMultiTypeVal(s, 1, registers, RAlloc)->GetUint256();
      rwHook->UpdateWField(addr, Balance, val);
    } else if (variant == "Code") {
      auto val = GetStatementInputVal(s, 1, registers, RAlloc);
      rwHook->UpdateWField(addr, Code, val);
    } else if (variant == "State") {
      auto key =
          GetStatementInputMultiTypeVal(s, 1, registers, RAlloc)->GetHash();
      auto val =
          GetStatementInputMultiTypeVal(s, 2, registers, RAlloc)->GetHash();
      // std::cout << "UpdateWStorage: \nAddress: " << to_hex(key)
      //           << "\nValue: " << to_hex(val) << "\n"
      //           << std::endl;
      rwHook->UpdateWStorage(addr, key, val);
    } else if (variant == "Suicide")
      rwHook->UpdateSuicide(addr);
    else if (variant == "Log") {
      std::cout << "Error: Should not see log." << std::endl;
      exit(-1);
    } else if (variant == "Failed") {
      std::cout << "Error: Should not see failed." << std::endl;
      exit(-1);
    } else if (variant == "GasUsed") {
      std::cout << "Error: Should not see gasUsed." << std::endl;
      exit(-1);
    } else {
      std::cout << "Error: Unknown fLoad variant " << variant << "."
                << std::endl;
      exit(-1);
    }
  }
  return std::make_shared<RWRecord>(rwHook->rState, rwHook->rChain,
                                    rwHook->wState, rwHook->readDetail, failed);
}

// RegisterFile
uint RegisterFile::cap() { return firstSection.capacity(); }
std::any RegisterFile::Get(uint index) {
  if (index < firstSectionSize) {
    if (DEBUG_TRACER) {
      assert(firstSectionSize == uint(firstSection.size()));
      assert(size == firstSectionSize + uint(secondSection.size()));
    }
    return firstSection[index];
  } else {
    if (DEBUG_TRACER) {
      assert(!isSnapshot);
      assert(fistSectionSize == uint(firstSection.size()));
      assert(size == fistSectionSize + uint(secondSection.size()));
    }
    return secondSection[index - firstSectionSize];
  }
}
void RegisterFile::AppendRegister(uint index, std::any val) {
  if (!firstSectionSealed) {
    if (DEBUG_TRACER) {
      assert(index == size);
      assert(!isSnapshot);
      assert(firstSectionSize == uint(firstSection.size()));
      assert(size == firstSectionSize + uint(secondSection.size()));
    }
    firstSection.push_back(val);
    firstSectionSize++;
    size++;
  } else {
    if (DEBUG_TRACER) {
      assert(index == size);
      assert(!isSnapshot);
      assert(firstSectionSize == uint(firstSection.size()));
      assert(size == firstSectionSize + uint(secondSection.size()));
    }
    secondSection.push_back(val);
    size++;
  }
}
void RegisterFile::ApplySnapshot(std::shared_ptr<RegisterFile> snapshot) {
  if (DEBUG_TRACER) {
    assert(firstSectionSealed &&
           snapshot->size() == snapshot->firstSectionSize);
    assert(snapshot->isSnapshot);
    assert(!snapshot->secondSection);
    assert(size == firstSectionSize);
    assert(!isSnapshot);
    assert(firstSectionSize == uint(firstSection.size()));
    assert(size == firstSectionSize + uint(secondSection.size()));
  }
  firstSection = snapshot->firstSection;
  firstSectionSize = snapshot->firstSectionSize;
  firstSectionSealed = snapshot->firstSectionSealed;
  size = snapshot->size;
}
void RegisterFile::AppendSegment(uint index, std::vector<std::any> seg) {
  std::cout << "AppendSegment index: " << index << ", size: " << seg.size()
            << std::endl;
  if (DEBUG_TRACER) {
    assert(size == index);
    assert(!isSnapshot);
    assert(firstSectionSize == uint(firstSection.size()));
    assert(size == fistSectionSize + uint(secondSection.size()));
  }
  if (firstSectionSealed) {
    secondSection.insert(secondSection.end(), seg.begin(), seg.end());
  } else {
    firstSection.insert(firstSection.end(), seg.begin(), seg.end());
    firstSectionSize += uint(seg.size());
  }
  size += uint(seg.size());
}
std::vector<std::any> RegisterFile::Slice(uint l, uint r) {
  if (DEBUG_TRACER) {
    assert(!firstSectionSealed && size == firstSectionSize);
    assert(l < firstSectionSize);
    assert(r <= firstSectionSize);
    assert(!isSnapshot);
    assert(firstSectionSize == uint(firstSection.size()));
    assert(size == firstSectionSize += uint(secondSection.size()));
  }
  auto ret = std::vector<std::any>();
  ret.assign(firstSection.begin() + l, firstSection.begin() + r);
  return ret;
}
void RegisterFile::AssertSnapshotEqual(std::shared_ptr<RegisterFile> other) {
  assert(size == other->size);
  assert(firstSectionSealed && other->firstSectionSealed);
  assert(isSnapshot);
  assert(other->isSnapshot);
  for (uint i = 1; i < size; i++) {
    // Assert
  }
}
void RegisterFile::AssertEqualRegisterValue(std::any a, std::any b) {
  auto type_name = a.type().name();
  if (strcmp(type_name, "St10shared_ptrIN4intx4uintILj256EEEE") == 0) {
    std::cout << "Error: Should never see raw uint256 in register" << std::endl;
    exit(-1);
  } else if (strcmp(type_name,
                    "St10shared_ptrIN8silkworm15MultiTypedValueEE") == 0) {
    // assert(!strcmp(std::any_cast<std::shared_ptr<MultiTypedValue>>)(a))
  }
}

// SNode
SNode::SNode(std::shared_ptr<Statement> s, uint nodeIndex,
             std::shared_ptr<STrace> st, std::shared_ptr<SNode> prev_,
             std::string prevGuardKey_) {
  auto registerMapping = st->RAlloc;
  op = s->op;
  opSeq = s->opSeq;
  statement = s;
  next = nullptr;
  beforeNextGuardNewRegisterSize = -1;
  seq = nodeIndex;
  prev = prev_;
  prevGuardKey = prevGuardKey_;
  inputRegisterIndices.resize(s->inputs.size());
  auto isLoadStateOrGetDataUint256 =
      (op->config.variant == "State" || op->config.variant == "GetDataUint256");
  if (prev && prev->opSeq > opSeq) opSeq = prev->opSeq;
  // if (!DEBUG_TRACER) statement = nullptr;
  st->ComputeDepAndJumpInfo();
  if (op->isReadOp || op->isLoadOp) {
    if (!isLoadStateOrGetDataUint256) {
      field = op->GetNodeType();
    }
    if (st->ANodeSet[nodeIndex]) {
      accountIndex = st->ANodeIndexToAccountIndex[nodeIndex];
      isANode = true;
      if (!isLoadStateOrGetDataUint256)
        fastAccountValueToID = AccountValueToID(field);
    } else {
      accountIndex = st->RLNodeIndexToAccountIndex[nodeIndex];
      isTLNode = st->TLNodeSet[nodeIndex];
    }
    isRLNode = true;
    fieldIndex = st->RLNodeIndexToFieldIndex[nodeIndex];
    if (!isLoadStateOrGetDataUint256)
      fastFieldValueToID = FieldValueToID(field);
  }
  if (isANode) {
    assert(accountIndex);
    beforeAccountHistorySize = accountIndex;
  } else {
    if (prev->isANode)
      beforeAccountHistorySize = prev->beforeAccountHistorySize + 1;
    else
      beforeAccountHistorySize = prev->beforeAccountHistorySize;
  }
  if (isRLNode) {
    assert(fieldIndex);
    beforeFieldHistorySize = fieldIndex;
  } else {
    if (prev->isRLNode)
      beforeFieldHistorySize = prev->beforeAccountHistorySize + 1;
    else
      beforeFieldHistorySize = prev->beforeFieldHistorySize;
  }
  fieldDependencies = st->SNodeInputFieldDependencies[nodeIndex];
  accountDependencies = st->SNodeInputAccountDependencies[nodeIndex];
  if (isRLNode && !isANode) {
    std::vector<uint> selfFDs;
    assert(accountIndex);
    for (auto fIndex : fieldDependencies) {
      auto nIndex = st->FieldIndexToRLNodeIndex[fIndex];
      auto aIndex = st->RLNodeIndexToAccountIndex[nIndex];
      assert(aIndex);
      if (aIndex == accountIndex) selfFDs.push_back(fIndex);
    }
    fieldDependenciesExcludingSelfAccount = SetDiff(fieldDependencies, selfFDs);
    accountDependenciesExcludingSelfAccount =
        SetDiff(accountDependencies, std::vector<uint>(1, accountIndex));
    if (!accountDependenciesExcludingSelfAccount.size())
      assert(!fieldDependenciesExcludingSelfAccount.size());
  }
  isJSPNode = st->JSPSet[nodeIndex];
  if (inputVals.size() < s->inputs.size()) inputVals.resize(s->inputs.size());
  auto i = 0;
  for (auto input : s->inputs) {
    if (input->IsConst())
      inputVals[i] = input->val;
    else {
      assert(registerMapping.count(input->id));
      inputRegisterIndices[i] = registerMapping[input->id];
      if (inputRegisterIndices[i] == 5) {
        std::cout << "when inputRegisterIndices = 5, input->id = " << input->id
                  << ", op id = " << input->originStatement->op->id
                  << std::endl;
      }
    }
    i++;
  }
  if (s->output && !s->output->IsConst()) {
    assert(registerMapping.count(s->output->id));
    auto rid = registerMapping[s->output->id];
    outputRegisterIndex = rid;
    beforeRegisterSize = rid;
  } else {
    assert(prev);
    if (!prev->outputRegisterIndex)
      beforeRegisterSize = prev->beforeRegisterSize;
    else
      beforeRegisterSize = prev->beforeRegisterSize + 1;
  }
  if (op->IsGuard()) {
    auto fStates = std::vector<std::shared_ptr<Statement>>();
    i = 0;
    for (auto fIndex : fieldDependencies) {
      fStates.push_back(st->Stats[st->FieldIndexToRLNodeIndex[fIndex]]);
    }
    fieldDependcyStatements = fStates;
  }
}
std::any SNode::GetInputVal(uint index,
                            std::shared_ptr<RegisterFile> registers) {
  auto rid = inputRegisterIndices[index];
  if (rid)
    return registers->Get(rid);
  else
    return inputVals[index];
}
std::any SNode::FastGetFVal(std::shared_ptr<AddrLocation> addrLoc,
                            std::shared_ptr<ExecEnv> env) {
  if (field == Coinbase)
    // pass
    return 0;
  else if (field == Timestamp)
    // pass
    return 0;
  else if (field == Number)
    // pass
    return 0;
  else if (field == Difficulty)
    return 0;
  else if (field == GasLimit)
    return 0;
  else if (field == Blockhash)
    return 0;
  else if (field == Exist)
    return 0;
  else if (field == Empty)
    return 0;
  else if (field == Balance)
    return 0;
  else if (field == Nonce)
    return 0;
  else if (field == CodeHash)
    return 0;
  else if (field == CodeSize)
    return 0;
  else if (field == Code)
    return 0;
  else if (field == Storage) {
    auto value = env->state.get_current_storage(
        addrLoc->address, std::any_cast<evmc::bytes32>(addrLoc->loc));
    return NewHashValue(value, env);
  } else if (field == CommittedStorage) {
    auto value = env->state.get_original_storage(
        addrLoc->address, std::any_cast<evmc::bytes32>(addrLoc->loc));
    return NewHashValue(value, env);
  } else {
    std::cout << "Error: Unknown FieldTypeValue " << field << std::endl;
  }
  return 0;
}
void SNode::AddStoreInfo(std::shared_ptr<PreplayResult> round,
                         std::shared_ptr<STrace> trace) {
  assert(op->isStoreOp);
  if (!roundResults) roundResults = std::make_shared<StoreInfo>();
  roundResults->AddRound(round);
  roundResults->AddAccountMatchMapping(trace);
}
void SNode::RemoveRef(uint64_t roundID) {
  auto newRefCount = SRemoveRef();
  if (!newRefCount) {
    if (prev && prev->GetRefCount()) {
      assert(prevGuardKey.size());
      assert(prev->guardedNext.count(prevGuardKey));
      prev->guardedNext.erase(prevGuardKey);
    }
  }
  if (roundResults) roundResults->ClearRound(roundID);
}
uint SNode::FastGetOrLoadAccountValueID(
    std::shared_ptr<ExecEnv> env, std::shared_ptr<AddrLocation> addrLoc,
    std::shared_ptr<RegisterFile> accountHistory,
    std::shared_ptr<RegisterFile> accountValHistory, bool &isNew) {
  if (DEBUG_TRACER) assert(op->isLoadOp || op->isReadOp);
  if (accountIndex < accountHistory->size)
    return std::any_cast<uint>(accountHistory->Get(accountIndex));
  if (DEBUG_TRACER) {
    assert(op->isLoad || op->isReadOp);
    assert(addrLoc->field == field);
  }
  uint vid;
  std::any val;
  if (field == Coinbase) {
    auto cb = env->header.beneficiary;
    if (accountValHistory) val = NewAddressValue(cb, env);
    vid =
        std::any_cast<std::map<evmc::address, uint>>(fastAccountValueToID)[cb];
  } else if (field == Timestamp) {
    auto time = env->header.timestamp;
    if (accountValHistory)
      val = NewUint256Value(std::make_shared<intx::uint256>(time), env);
    vid = std::any_cast<std::map<uint64_t, uint>>(fastAccountValueToID)[time];
  } else if (field == Number) {
    auto number = env->header.number;
    if (accountValHistory)
      val = NewUint256Value(std::make_shared<intx::uint256>(number), env);
    vid = std::any_cast<std::map<uint64_t, uint>>(fastAccountValueToID)[number];
  } else if (field == Difficulty) {
    auto diff = env->header.difficulty;
    if (accountValHistory)
      val = NewUint256Value(std::make_shared<intx::uint256>(diff), env);
    vid =
        std::any_cast<std::map<uint64_t, uint>>(fastAccountValueToID)[diff[0]];
  } else if (field == GasLimit) {
    auto gasLimit = env->header.gas_limit;
    if (accountValHistory)
      val = NewUint256Value(std::make_shared<intx::uint256>(gasLimit), env);
    vid =
        std::any_cast<std::map<uint64_t, uint>>(fastAccountValueToID)[gasLimit];
  } else if (field == Blockhash) {
    auto value = evmc::bytes32{};
    if (accountValHistory) val = NewHashValue(evmc::bytes32{}, env);
    vid = std::any_cast<std::map<evmc::bytes32, uint>>(
        fastAccountValueToID)[value];
  } else if (field == Exist || field == Empty || field == Balance ||
             field == CodeHash || field == Storage ||
             field == CommittedStorage || field == Nonce || field == CodeSize ||
             field == Code) {
    accountHistory->AppendRegister(accountIndex, vid);
    isNew = true;
    return 0;  // ZYFCHANGED
  } else {
    std::cout << "Error: Unkonwn fieldNodeType " << field << std::endl;
    exit(-1);
  }
  if (DEBUG_TRACER) assert(accountHistory->firstSectionSealed == false);
  std::cout << "DEBUG: 1" << std::endl;
  accountHistory->AppendRegister(accountIndex, vid);
  if (accountValHistory) accountValHistory->AppendRegister(accountIndex, val);
  isNew = true;
  return vid;
}
uint SNode::DispatchBasedFastLoadFieldValueID(
    std::shared_ptr<ExecEnv> env, std::shared_ptr<AddrLocation> addrLoc,
    std::shared_ptr<RegisterFile> fieldHistory) {
  if (DEBUG_TRACER) {
    assert(op->isLoadOp || op->isReadOp);
    assert(addrLoc->field == field);
  }
  auto f = dispatchFastLoadFieldFuncTable[addrLoc->field];
  uint vid;
  if (f)
    vid = f(env, addrLoc, fastAccountValueToID);
  else {
    std::cout << "Error: Wrong field " << addrLoc->field << std::endl;
    exit(-1);
  }
  fieldHistory->AppendRegister(fieldIndex, vid);
  return vid;
}
std::any SNode::Execute(std::shared_ptr<ExecEnv> env,
                        std::shared_ptr<RegisterFile> registers) {
  return CreateMultiTypedValueIfNeed(executeWithoutCreateMTV(env, registers),
                                     env);
}
uint SNode::GetOrLoadAccountValueID(
    std::shared_ptr<ExecEnv> env, std::shared_ptr<RegisterFile> registers,
    std::shared_ptr<RegisterFile> accountHistory, bool &ok) {
  std::cout << "GetOrLoadAccountValueID" << std::endl;
  ok = false;
  if (accountHistory) {
    if (accountIndex < accountHistory->size) {
      return std::any_cast<uint>(accountHistory->Get(accountIndex));
    }
  }
  uint vid;
  std::any val;
  if (op->isReadOp) {
    val = Execute(env, registers);
    auto k = GetGuardKey(val);
    vid = accountValueToID[k];
  } else {
    vid = 0;
    // std::cout << "DEBUG: EE" << std::endl;
    // auto addr = std::any_cast<std::shared_ptr<MultiTypedValue>>(
    //                 GetInputVal(0, registers))
    //                 ->GetAddress();
    // auto changedby = std::any_cast<std::shared_ptr<TxResID>>(
    //     env->state.GetAccountDepValue(addr));
    // val = changedby;
    // if (changedby == DEFAULT_TXRESID) {
    //   vid = 0;
    // } else {
    //   auto depHash = changedby->Hash();
    //   auto k = GetGuardKey(depHash);
    //   vid = accountValueToID[k];
    // }
    // std::cout << vid << std::endl;
  }
  if (accountHistory) {
    accountHistory->AppendRegister(accountIndex, vid);
  }
  ok = true;
  return vid;
}
uint SNode::LoadFieldValueID(std::shared_ptr<ExecEnv> env,
                             std::shared_ptr<RegisterFile> registers,
                             std::shared_ptr<RegisterFile> fieldHistory,
                             std::any &val) {
  std::cout << "LoadFieldValueID" << std::endl;
  val = Execute(env, registers);
  auto k = GetGuardKey(val);
  auto vid = fieldValueToID[k];
  if (fieldHistory) fieldHistory->AppendRegister(fieldIndex, vid);
  return vid;
}
std::shared_ptr<SNode> SNode::GetNextNode(
    std::shared_ptr<RegisterFile> registers) {
  if (op->IsGuard()) {
    auto k = registers->Get(inputRegisterIndices[0]);
    std::cout << inputRegisterIndices[0] << std::endl;
    auto gk = GetGuardKey(k);
    std::cout << "gk: " << gk << std::endl;
    return guardedNext[gk];
  } else
    return next;
}
std::any SNode::executeWithoutCreateMTV(
    std::shared_ptr<ExecEnv> env, std::shared_ptr<RegisterFile> registers) {
  env->inputs = inputVals;
  auto i = 0;
  for (auto rid : inputRegisterIndices) {
    if (rid) {
      std::cout << "rid: " << rid << std::endl;
      env->inputs[i] = registers->Get(rid);
      if (rid == 5) {
        std::cout << "val: "
                  << std::any_cast<std::shared_ptr<MultiTypedValue>>(
                         env->inputs[0])
                         ->GetCacheKey()
                  << std::endl;
      }
    }
    i++;
  }
  env->config = std::make_shared<OpConfig>(op->config);
  return op->impFunc(env);
}
// StoreInfo
void StoreInfo::AddRound(std::shared_ptr<PreplayResult> round) {
  for (auto r : rounds) {
    if (!r) continue;
    assert(r->roundID != round->roundID);
    assert(receipt->cumulative_gas_used == round->receipt->cumulative_gas_used);
    assert(receipt->success == round->receipt->success);
    assert(receipt->logs.size() == round->receipt->logs.size());
  }
  rounds.push_back(round);
}
void StoreInfo::SetupRoundMapping(std::shared_ptr<RegisterFile> registers,
                                  std::shared_ptr<RegisterFile> accounts,
                                  std::shared_ptr<RegisterFile> fields,
                                  std::shared_ptr<PreplayResult> round) {
  for (auto aIndex : storeAccountIndices) {
    auto aVId = *std::any_cast<std::shared_ptr<uint>>(accounts->Get(aIndex));
    assert(aVId);
    if (!storeAccountIndexToAVIdToRoundMapping.count(aIndex))
      storeAccountIndexToAVIdToRoundMapping[aIndex] =
          std::map<uint, std::shared_ptr<RoundMapping>>();
    if (!storeAccountIndexToAVIdToRoundMapping[aIndex].count(aVId))
      storeAccountIndexToAVIdToRoundMapping[aIndex][aVId] =
          std::make_shared<RoundMapping>();
    auto rm = storeAccountIndexToAVIdToRoundMapping[aIndex][aVId];
    evmc::address addr;
    auto addrOrRId = accountIndexToAddressOrRId[aIndex];
    auto name_ = addrOrRId.type().name();
    if (!strcmp(name_, "St10shared_ptrIN4evmc7addressEE"))
      addr = std::any_cast<evmc::address>(addrOrRId);
    else if (!strcmp(name_, "j"))
      addr = std::any_cast<std::shared_ptr<MultiTypedValue>>(
                 registers->Get(std::any_cast<uint>(addrOrRId)))
                 ->GetAddress();
    else {
      std::cout << "Error: Unknown type " + std::string(name_) << std::endl;
      exit(-1);
    }
    auto accountDeps = storeAccountIndexToStoreAccountDependencies[aIndex];
    std::string adk = "";
    bool aok = false;
    GetDepsKey(accountDeps, accounts, adk, aok);
    assert(aok);
    auto arounds = rm->accountDepsToRounds[adk];
    arounds.push_back(round);
    rm->accountDepsToRounds[adk] = arounds;

    auto fieldDeps = storeAccountIndexToStoreFieldDependencies[aIndex];
    std::string afk = "";
    bool fok = false;
    GetDepsKey(fieldDeps, fields, afk, fok);
    assert(fok);
    auto frounds = rm->fieldDepsToRounds[afk];
    frounds.push_back(round);
    rm->fieldDepsToRounds[afk] = frounds;

    auto varRIndices = storeAccountIndexToStoreVarRegisterIndices[aIndex];
    auto vk = GetValsKey(varRIndices, registers);
    auto vrounds = rm->storeValuesToRounds[vk];
    vrounds.push_back(round);
    rm->storeValuesToRounds[vk] = vrounds;
  }
}
void StoreInfo::AddAccountMatchMapping(std::shared_ptr<STrace> trace) {
  if (accountIndexToAddressOrRId.size() == 0)
    accountIndexToAddressOrRId = trace->AccountIndexToAddressOrRId;
  else {
    if (DEBUG_TRACER)
      AssertAAMapEqual(accountIndexToAddressOrRId,
                       trace->AccountIndexToAddressOrRId);
  }
  if (storeAccountIndices.size() == 0)
    storeAccountIndices = trace->StoreAccountIndices;
  else {
    if (DEBUG_TRACER)
      AssertUArrayEqual(storeAccountIndices, trace->StoreAccountIndices);
  }
  if (storeAccountIndexToStoreFieldDependencies.size() == 0)
    storeAccountIndexToStoreFieldDependencies =
        trace->StoreAccountIndexToStoreFieldDependencies;
  else {
    if (DEBUG_TRACER)
      AssertADMapEqual(storeAccountIndexToStoreFieldDependencies,
                       trace->StoreAccountIndexToStoreFieldDependencies);
  }
  if (storeAccountIndexToStoreAccountDependencies.size() == 0)
    storeAccountIndexToStoreFieldDependencies =
        trace->StoreAccountIndexToStoreAccountDependencies;
  else {
    if (DEBUG_TRACER)
      AssertADMapEqual(storeAccountIndexToStoreAccountDependencies,
                       trace->StoreAccountIndexToStoreAccountDependencies);
  }
  if (storeAccountIndexToStoreVarRegisterIndices.size() == 0)
    storeAccountIndexToStoreVarRegisterIndices =
        trace->StoreAccountIndexToStoreVarRegisterIndices;
  else {
    if (DEBUG_TRACER)
      AssertADMapEqual(storeAccountIndexToStoreVarRegisterIndices,
                       trace->StoreAccountIndexToStoreVarRegisterIndices);
  }
  if (storeNodeIndexToAccountIndex.size() == 0)
    storeNodeIndexToAccountIndex = trace->StoreNodeIndexToStoreAccountIndex;
  else {
    if (DEBUG_TRACER)
      AssertUUMapEqual(storeNodeIndexToAccountIndex,
                       trace->StoreNodeIndexToStoreAccountIndex);
  }
}
void StoreInfo::ClearRound(uint64_t roundID) {
  _removeRound(rounds, roundID);
  for (auto a : storeAccountIndexToAVIdToRoundMapping) {
    for (auto b : a.second) {
      for (auto rs : b.second->storeValuesToRounds)
        _removeRound(rs.second, roundID);
      for (auto rs : b.second->accountDepsToRounds)
        _removeRound(rs.second, roundID);
      for (auto rs : b.second->fieldDepsToRounds)
        _removeRound(rs.second, roundID);
    }
  }
}

// SRefCount
uint SRefCount::GetRefCount() { return refCount; }
uint SRefCount::SRemoveRef() {
  assert(refCount > 0);
  refCount--;
  return refCount;
}
uint SRefCount::AddRef() {
  refCount++;
  return refCount;
}

// AccountNodeJumpDef
void AccountNodeJumpDef::RemoveRef() {
  auto newRefCount = SRemoveRef();
  if (newRefCount == 0) {
    // if (inJumpNode && inJumpNode->GetRe)
  }
}
// AccountSearchTrieNode
AccountSearchTrieNode::AccountSearchTrieNode(std::shared_ptr<SNode> node)
    : lRNode(node),
      exit_(nullptr),
      addrLoc(nullptr),
      isStore(node->op->isStoreOp),
      isLoad(node->op->isLoadOp),
      isRead(node->op->isReadOp) {}
void AccountSearchTrieNode::RemoveRef(uint64_t roundID) {
  SRemoveRef();
  if (rounds.size()) _removeRound(rounds, roundID);
}
void AccountSearchTrieNode::getOrCreateJumpDef(
    std::vector<std::shared_ptr<AccountNodeJumpDef>> &jt,
    std::shared_ptr<AccountNodeJumpDef> &jd, uint vid) {
  assert(vid > 0);
  auto targetLength = vid + 1;
  int increase = int(targetLength) - jt.size();
  for (auto i = 0; i < increase; i++) jt.push_back(nullptr);
  jd = jt[vid];
  if (!jd) {
    jd = std::make_shared<AccountNodeJumpDef>();
    jt[vid] = jd;
    jd->inJumpNode = shared_from_this();
    jd->inJumpAVId = vid;
  }
}
std::shared_ptr<AccountNodeJumpDef> AccountSearchTrieNode::GetOrCrewateAJumpDef(
    uint vid) {
  std::vector<std::shared_ptr<AccountNodeJumpDef>> jt;
  std::shared_ptr<AccountNodeJumpDef> jd;
  getOrCreateJumpDef(jt, jd, vid);
  jumpTable = jt;
  return jd;
}
std::shared_ptr<AccountNodeJumpDef> AccountSearchTrieNode::GetAJumpDef(
    uint vid) {
  if (vid == 0 || vid >= jumpTable.size()) return nullptr;
  return jumpTable[vid];
}
std::shared_ptr<AddrLocation> AccountSearchTrieNode::getAddrLoc(
    std::shared_ptr<RegisterFile> registers) {
  if (lRNode->op->isReadOp) {
    auto variant = lRNode->op->config.variant;
    AddrLocation addLoc;
    if (variant == "Coinbase")
      addLoc.field = Coinbase;
    else if (variant == "Timestamp")
      addLoc.field = Timestamp;
    else if (variant == "Number")
      addLoc.field = Number;
    else if (variant == "Difficulty")
      addLoc.field = Difficulty;
    else if (variant == "GasLimit")
      addLoc.field = GasLimit;
    else if (variant == "Hash") {
      assert(lRNode->inputVals.size() > 0);
      uint64_t num = (*(std::any_cast<std::shared_ptr<MultiTypedValue>>(
                            lRNode->GetInputVal(0, registers))
                            ->GetUint256()))[0];
      addLoc.field = Blockhash;
      addLoc.loc = num;
    } else {
      std::cout << "Error: Unknown fRead variant." << std::endl;
    }
    return std::make_shared<AddrLocation>(addLoc);
  } else if (lRNode->op->isLoadOp) {
    assert(lRNode->inputVals.size() > 0);
    auto addr = std::any_cast<std::shared_ptr<MultiTypedValue>>(
                    lRNode->GetInputVal(0, registers))
                    ->GetAddress();
    AddrLocation addLoc;
    addLoc.address = addr;
    auto variant = lRNode->op->config.variant;
    if (variant == "Nonce")
      addLoc.field = Nonce;
    else if (variant == "Balance")
      addLoc.field = Balance;
    else if (variant == "Exist")
      addLoc.field = Exist;
    else if (variant == "Empty")
      addLoc.field = Empty;
    else if (variant == "CodeHash")
      addLoc.field = CodeHash;
    else if (variant == "CodeSize")
      addLoc.field = CodeSize;
    else if (variant == "Code")
      addLoc.field = Code;
    else if (variant == "State") {
      assert(lRNode->inputVals.size() == 2);
      addLoc.field = Storage;
    } else if (variant == "CommittedStorage") {
      assert(lRNode->inputVals.size() == 2);
      addLoc.field = CommittedStorage;
    } else {
      std::cout << "Error: Unknown fLoad variant." << std::endl;
      exit(-1);
    }
    return std::make_shared<AddrLocation>(addLoc);
  } else {
    std::cout << "Error: Should never read here." << std::endl;
    exit(-1);
  }
  return nullptr;
}
void AccountSearchTrieNode::SetAddrLoc(
    std::shared_ptr<RegisterFile> registers) {
  assert(lRNode->isRLNode);
  assert(!addLoc);
  addrLoc = getAddrLoc(registers);
}
// FieldSearchTrieNode
std::shared_ptr<FieldNodeJumpDef> FieldSearchTrieNode::GetAJumpDef(uint avid) {
  return getJumpDef(aJumpTable, avid);
}
std::shared_ptr<FieldNodeJumpDef> FieldSearchTrieNode::GetFJumpDef(uint fvid) {
  return getJumpDef(fJumpTable, fvid);
}
std::shared_ptr<FieldNodeJumpDef> FieldSearchTrieNode::getJumpDef(
    std::vector<std::shared_ptr<FieldNodeJumpDef>> table, uint vid) {
  if (!vid || vid >= static_cast<uint>(table.size())) return nullptr;
  return table[vid];
}

// TraceTrie
static std::mutex gcMutex;
void TraceTrie::InsertTrace(std::shared_ptr<STrace> trace,
                            std::shared_ptr<PreplayResult> round,
                            std::shared_ptr<TraceTrieSearchResult> result,
                            std::shared_ptr<ReuseStatus> reuseStatus) {
  auto noOvermatching = true;
  auto noMemorization = true;
  gcMutex.lock();
  auto stats = trace->Stats;
  if (!stats.size()) return;
  auto preHead = std::make_shared<SNode>(stats[0], 0, trace, nullptr, "");
  preHead->next = head;
  auto n = preHead;
  auto currentTraceNodes = std::vector<std::shared_ptr<SNode>>();
  auto refNodes = std::vector<std::shared_ptr<SNode>>();
  auto newNodeCount = uint{0};
  auto i = 0;
  std::string gk = "";
  for (auto s : stats) {
    n = insertStatement(n, gk, s, uint(i), trace, result);
    assert(n->seq == uint(i));
    currentTraceNodes.push_back(n);
    refNodes.push_back(n);
    if (n->GetRefCount() == 0) newNodeCount++;
    i++;
  }
  std::shared_ptr<void> pathID = n;
  assert(!head || head == preHead->next);
  head = preHead->next;
  auto firstStoreNode = currentTraceNodes[trace->FirstStoreNodeIndex];
  firstStoreNode->AddStoreInfo(round, trace);
  totalTraceCount++;
  // ZYFSKIP
  UpdateTraceSize(trace->RegisterFileSize);
  TrackRoundRefNodes(refNodes, newNodeCount, round, pathID);
  gcMutex.unlock();
}
std::shared_ptr<TraceTrieSearchResult> TraceTrie::SearchTraceTrie(
    IntraBlockState &statedb, BlockHeader header,
    std::shared_ptr<GlobalCache> globalCache) {
  std::cout << "SearchTraceTrie" << std::endl;
  auto noOvermatching = false;
  std::shared_ptr<SNode> node;
  auto registers = std::make_shared<RegisterFile>(registerSize);
  auto fieldHistory = std::make_shared<RegisterFile>(registerSize);
  auto accountHistory = std::make_shared<RegisterFile>(registerSize);
  auto env = std::make_shared<ExecEnv>(statedb, header);
  auto accountValHistory = std::make_shared<RegisterFile>(registerSize);
  auto accountLaneRounds = std::vector<std::shared_ptr<PreplayResult>>();
  auto fieldLaneRounds = std::vector<std::shared_ptr<PreplayResult>>();
  auto traceStatus = std::make_shared<TraceStatus>();
  auto accountHit = false;
  auto fieldHit = false;
  auto opHit = false;
  auto hit = false;
  auto fNode = std::shared_ptr<FieldSearchTrieNode>();
  auto deferFunc = [&]() {
    uint64_t fieldPotentialReadCount{0};
    if (node->isRLNode) {
      if (hit) {
        std::cout << "Error: Hit should be on store op." << std::endl;
        exit(-1);
      }
      fieldPotentialReadCount = static_cast<uint64_t>(node->fieldIndex);
    } else {
      if (node->beforeFieldHistorySize <= 1) {
        std::cout << "Error: before field history size not bigger than 1."
                  << std::endl;
        exit(-1);
      }
      fieldPotentialReadCount =
          static_cast<uint64_t>(node->beforeFieldHistorySize) - 1;
    }
    traceStatus->fieldPotentialReadCount = fieldPotentialReadCount;
    traceStatus->totalNodes = static_cast<uint64_t>(node->seq);
    traceStatus->totalOpNodes = node->opSeq;
    traceStatus->totalTraceCount = roundCountByPathID.size();
    traceStatus->roundCount = static_cast<int>(refedRoundCount);
    auto result = std::make_shared<TraceTrieSearchResult>();
    result->node = node;
    result->hit = hit;
    result->registers = registers;
    result->fieldHistory = fieldHistory;
    result->accountHistory = accountHistory;
    result->accountValHistory = accountValHistory;
    result->env = env;
    result->storeInfo = node->roundResults;
    result->accountLaneRounds = accountLaneRounds;
    result->fieldLaneRounds = fieldLaneRounds;
    result->traceStatus = traceStatus;
    result->traceStatus->searchResult = result;
    if (accountHit) {
      traceStatus->traceHitType = AllDepHit;
      result->round = GetFirstNonEmptyRound(accountLaneRounds);
    } else if (fieldHit) {
      if (traceStatus->totalAccountLaneJumps >
              traceStatus->totalAccountLaneFailedJumps ||
          traceStatus->totalFieldLaneAJumps >
              traceStatus->totalFieldLaneFailedAJumps) {
        traceStatus->traceHitType = PartialHit;
      } else
        traceStatus->traceHitType = AllDeltaHit;
      result->round = GetFirstNonEmptyRound(fieldLaneRounds);
    } else if (opHit) {
      traceStatus->traceHitType = OpHit;
      result->round = GetFirstNonEmptyRound(node->roundResults->rounds);
    }
    return result;
  };

  if (accountHead) {
    if (noOvermatching) {
      std::cout << "Error: Account head should not exist without over matching."
                << std::endl;
      exit(-1);
    }
    searchAccountLane(node, fNode, accountLaneRounds, hit, accountHead, env,
                      registers, accountHistory, accountValHistory,
                      fieldHistory, traceStatus);
    if (hit) accountHit = true;
  } else {
    fNode = fieldHead;
    if (fNode) node = fNode->lRNode;
  }
  if (hit) {
    return deferFunc();
  }
  if (fNode) {
    searchFieldLane(fNode, node, fieldLaneRounds, hit, fNode, node, env,
                    registers, accountHistory, accountValHistory, fieldHistory,
                    traceStatus);
    if (hit) fieldHit = true;
  } else {
    if (node) {
      std::cout
          << "Error:: Node should be nullptr when fieldLane is not available."
          << std::endl;
      exit(-1);
    }
    node = head;
  }
  if (hit) {
    return deferFunc();
  }
  node =
      searchOpLane(node, env, accountHistory, accountValHistory, fieldHistory,
                   registers, traceStatus, noOvermatching, hit);
  if (hit) opHit = true;  // hit here
  return deferFunc();
}
std::shared_ptr<SNode> TraceTrie::searchOpLane(
    std::shared_ptr<SNode> nStart, std::shared_ptr<ExecEnv> env,
    std::shared_ptr<RegisterFile> accountHistory,
    std::shared_ptr<RegisterFile> accountValHistory,
    std::shared_ptr<RegisterFile> fieldHistory,
    std::shared_ptr<RegisterFile> registers,
    std::shared_ptr<TraceStatus> traceStatus, bool noOvermatching, bool &hit) {
  auto node = nStart;
  while (1) {
    auto jHead = node->jumpHead;
    auto beforeJumpNode = node;
    if (jHead) {
      auto jNode = jHead;
      std::cout << "OpLaneJump" << std::endl;
      node = OpLaneJump(jNode, node, accountHistory, fieldHistory, registers,
                        beforeJumpNode, traceStatus, noOvermatching);
    }
    if (beforeJumpNode == node) {
      std::cout << "beforeJumpNode == node" << std::endl;
      std::any fVal = 0;
      if (!noOvermatching && node->isANode) {
        auto newAccount = false;
        auto aVId = node->GetOrLoadAccountValueID(env, registers,
                                                  accountHistory, newAccount);
        if (newAccount) {
          if (node->op->isLoadOp) {
            traceStatus->accountReadCount++;
            if (!aVId) traceStatus->accountReadUnknownCount++;
          }
        }
      }
      traceStatus->executedNodes++;
      if (node->isRLNode) {
        std::cout << "fVal after LoadFieldValueID" << std::endl;
        auto fVId = node->LoadFieldValueID(env, registers, fieldHistory, fVal);
        traceStatus->executedInputNodes++;
        traceStatus->fieldActualReadCount++;
        if (!fVId) {
          traceStatus->fieldReadUnknownCount++;
          if (node->op->isReadOp) {
            traceStatus->chainReadUnknownCount++;
          }
        }
        if (node->op->isReadOp) {
          traceStatus->executedChainInputNodes++;
        }
      } else {
        std::cout << "fVal after Execute. output id: "
                  << node->statement->output->id
                  << ", op id: " << node->statement->op->id
                  << "\ninput[0] id: " << node->statement->inputs[0]->id;
        if (node->statement->inputs[0]->originStatement)
          std::cout << ", input[0] op: "
                    << node->statement->inputs[0]->originStatement->op->id;
        std::cout << std::endl;
        fVal = node->Execute(env, registers);
      }
      if (node->outputRegisterIndex) {
        std::cout << "node->outputRegisterIndex: " << node->outputRegisterIndex
                  << "\nfVal: " << fVal.type().name() << std::endl;
        registers->AppendRegister(node->outputRegisterIndex, fVal);
      } else
        std::cout << "no outputRegisterIndex" << std::endl;
      std::cout << "name: " << node->op->name << "\nfield: " << node->field
                << "\nvariant: " << node->op->config.variant << std::endl;
      node = node->GetNextNode(registers);
    } else
      traceStatus->opLaneSuccessfulJumps++;
    if (!node) {
      node = beforeJumpNode;
      hit = false;
      break;
    }
    if (node->op->isStoreOp) {
      hit = true;
      break;
    }
  }
  return node;
}
std::shared_ptr<SNode> TraceTrie::OpLaneJump(
    std::shared_ptr<OpSearchTrieNode> jNode, std::shared_ptr<SNode> node,
    std::shared_ptr<RegisterFile> accountHistory,
    std::shared_ptr<RegisterFile> fieldHistory,
    std::shared_ptr<RegisterFile> registers,
    std::shared_ptr<SNode> beforeJumpNode,
    std::shared_ptr<TraceStatus> traceStatus, bool noOvermatching) {
  int aCheckCount{0}, fCheckCount{0};
  while (1) {
    if (jNode->isAccountJump) {
      if (noOvermatching) {
        std::cout << "Error: Should not have accountJump when overmatching is "
                     "disables."
                  << std::endl;
        exit(-1);
      }
      auto aOk = false;
      auto aKey = GetOpJumpKey(accountHistory, jNode->vIndices, aOk);
      std::shared_ptr<OpNodeJumpDef> jd;
      if (aOk) {
        jd = jNode->GetMapJumpDef(std::make_shared<std::vector<uint>>(aKey));
        traceStatus->totalOpLaneAJumps++;
        traceStatus->totalFieldLaneFJumpKeys +=
            static_cast<uint64_t>(jNode->vIndices.size());
        if (!jd) traceStatus->totalOpLaneFailedAJumps++;
      }
      if (!jd) {
        if (jNode->exit_) {
          jNode = jNode->exit_->next;
        } else
          jNode = nullptr;
      } else {
        if (jd->fieldHistorySegment.size() > 0) {
          fieldHistory->AppendSegment(node->beforeFieldHistorySize,
                                      jd->fieldHistorySegment);
        }
        if (jd->registerSegment.size() > 0) {
          registers->AppendSegment((node->beforeRegisterSize),
                                   jd->registerSegment);
        }
        jNode = jd->next;
        if (jNode)
          node = jNode->opNode;
        else if (jd->dest)
          node = jd->dest;
      }
    } else {
      auto fOk = false;
      auto fKey = GetOpJumpKey(fieldHistory, jNode->vIndices, fOk);
      std::shared_ptr<OpNodeJumpDef> jd;
      if (fOk) {
        jd = jNode->GetMapJumpDef(std::make_shared<std::vector<uint>>(fKey));
        traceStatus->totalOpLaneFJumps++;
        traceStatus->totalOpLaneFJumpKeys +=
            static_cast<uint64_t>(jNode->vIndices.size());
        if (!jd) traceStatus->totalOpLaneFailedFJumps++;
      }
      if (!jd) {
        jNode = nullptr;
      } else {
        if (node->isJSPNode && node->op->isLoadOp &&
            node->fieldDependencies.size() > 0 && !jd->next) {
          fieldHistory->AppendRegister(node->fieldIndex,
                                       jd->fieldHistorySegment[0]);
        }
        if (jd->registerSegment.size() > 0) {
          registers->AppendSegment(node->beforeRegisterSize,
                                   jd->registerSegment);
        }
        jNode = jd->next;
        if (jNode) {
          node = jNode->opNode;
        } else if (jd->dest)
          node = jd->dest;
      }
    }
    if (!jNode) break;
  }
  return node;
}
void TraceTrie::UpdateTraceSize(uint size) {
  if (size > registerSize) registerSize = size;
  Preallocate(registerSize);
}
void TraceTrie::Preallocate(uint size) {
  for (auto i = preAllocatedExecEnvs.size(); i < 2; i++) {
    preAllocatedExecEnvs.push_back(nullptr);
  }
  for (auto i = preAllocatedHistory.size(); i < 4; i++) {
    preAllocatedHistory.push_back(nullptr);
  }
  for (auto i = preAllocatedRegisters.size(); i < 2; i++) {
    preAllocatedRegisters.push_back(nullptr);
  }
}
void TraceTrie::TrackRoundRefNodes(std::vector<std::shared_ptr<SNode>> refNodes,
                                   uint newNodeCount,
                                   std::shared_ptr<PreplayResult> round,
                                   std::shared_ptr<void> roundPathID) {
  if (newNodeCount) {
    for (auto n : refNodes) {
      assert(n->Addref());
    }
    auto r = std::make_shared<TrieRoundRefNodes>();
    r->refNodes = refNodes;
    r->roundID = round->roundID;
    r->round = round;
    r->roundPathID = roundPathID;
    roundCountByPathID[roundPathID]++;
    refedRoundCount++;
    trieNodeCount += static_cast<int64_t>(newNodeCount);
    if (!roundRefNodesHead) {
      assert((!roundRefNodesTail));
      assert(uint(refNodes.size()) == newNodeCount);
      roundRefNodesHead = r;
      roundRefNodesTail = r;
    } else {
      assert(!roundRefNodesTail->next);
      roundRefNodesTail->next = r;
      roundRefNodesTail = r;
    }
    GCRoundNodes();
  }
  return;
}

void TraceTrie::GCRoundNodes() {
  assert(roundRefNodesHead && roundRefNodesTail);
  if (refedRoundCount > uint(121)) {
    auto head = roundRefNodesHead;
    auto removed = RemoveRoundRef(head);
    auto roundCount = roundCountByPathID[head->roundPathID];
    if (roundCount < 1) {
      std::cout << "Error: roundCount is below 1." << std::endl;
      exit(-1);
    } else if (roundCount == 1)
      roundCountByPathID.erase(head->roundPathID);
    else
      roundCountByPathID[head->roundPathID]--;
    roundRefNodesHead = head->next;
  }
}
uint TraceTrie::RemoveRoundRef(std::shared_ptr<TrieRoundRefNodes> rf) {
  auto removedNodes = int64_t{0};
  for (auto n : rf->refNodes) {
    n->RemoveRef(rf->roundID);
    if (n->GetRefCount() == 0) removedNodes++;
  }
  refedRoundCount--;
  trieNodeCount -= static_cast<int64_t>(removedNodes);
  assert(refedRoundCount >= 0);
  assert(trieNodeCount >= 0);
  return static_cast<uint>(removedNodes);
}
std::shared_ptr<SNode> TraceTrie::insertStatement(
    std::shared_ptr<SNode> pNode, std::string &guardKey,
    std::shared_ptr<Statement> s, uint nodeIndex, std::shared_ptr<STrace> trace,
    std::shared_ptr<TraceTrieSearchResult> result) {
  auto registerMapping = trace->RAlloc;
  if (!pNode) {
    std::cout << "Error: pNode should never be nullptr." << std::endl;
    exit(-1);
  }
  auto node = pNode->next;
  if (pNode->op->IsGuard()) {
    assert(guardKey.size());
    node = pNode->guardedNext[guardKey];
  }
  if (!node) {
    node = std::make_shared<SNode>(s, nodeIndex, trace, pNode, guardKey);
    if (pNode->op->IsGuard()) {
      if (pNode->op->IsGuard()) {
        std::cout << "pNode->guardedNext key: " << guardKey << std::endl;
        pNode->guardedNext[guardKey] = node;
      }
    } else {
      pNode->next = node;
    }
  }
  if (node->op->IsGuard()) {
    std::shared_ptr<RegisterFile> registers;
    if (result) registers = result->registers;
    std::cout << node->op->name << std::endl;
    guardKey =
        GetGuardKey(GetStatementOutputVal(s, registers, registerMapping));

  } else
    guardKey = "";
  return node;
}
void TraceTrie::searchAccountLane(
    std::shared_ptr<SNode> &node, std::shared_ptr<FieldSearchTrieNode> &fNode,
    std::vector<std::shared_ptr<PreplayResult>> &accountLaneRounds, bool &ok,
    std::shared_ptr<AccountSearchTrieNode> aNode, std::shared_ptr<ExecEnv> env,
    std::shared_ptr<RegisterFile> registers,
    std::shared_ptr<RegisterFile> accountHistory,
    std::shared_ptr<RegisterFile> accountValHistory,
    std::shared_ptr<RegisterFile> fieldHistory,
    std::shared_ptr<TraceStatus> traceStatus) {
  ok = false;
  node = aNode->lRNode;
  auto registerSnapshotToApply = std::make_shared<RegisterFile>(registerSize);
  auto fieldHistorySnapshotToApply =
      std::make_shared<RegisterFile>(registerSize);
  while (1) {
    auto newAccount = false;
    auto aVId = aNode->lRNode->FastGetOrLoadAccountValueID(
        env, aNode->addrLoc, accountHistory, accountValHistory, newAccount);
    if (newAccount) {
      if (aNode->lRNode->op->isReadOp) {
        traceStatus->executedNodes++;
        traceStatus->executedInputNodes++;
        traceStatus->executedChainInputNodes++;
        traceStatus->fieldActualReadInputNodes++;
        if (!aVId) {
          traceStatus->fieldReadUnknownCount++;
          traceStatus->chainReadUnknownCount++;
        }
      } else {
        traceStatus->accountReadCount++;
        if (!aVId) traceStatus->accountReadCount++;
      }
    }
    std::shared_ptr<AccountNodeJumpDef> jd = nullptr;
    if (aVId) {
      jd = aNode->GetAJumpDef(aVId);
      traceStatus->totalAccountLaneJumps++;
      traceStatus->totalAccountLaneJumpKeys++;
      if (!jd) traceStatus->totalAccountLaneFailedJumps++;
    }
    if (!jd) {
      fNode = aNode->exit_;
      if (registerSnapshotToApply) {
        registers->ApplySnapshot(registerSnapshotToApply);
        fieldHistory->ApplySnapshot(registerSnapshotToApply);
      }
      break;
    } else {
      registerSnapshotToApply = jd->registerSnapshot;
      fieldHistorySnapshotToApply = jd->fieldHistorySnapshot;
      aNode = jd->dest;
      node = aNode->lRNode;
    }
    if (aNode->isStore) {
      accountLaneRounds = aNode->rounds;
      registers->ApplySnapshot(registerSnapshotToApply);
      fieldHistory->ApplySnapshot(fieldHistorySnapshotToApply);
      ok = true;
      break;
    }
  }
  return;
}
void TraceTrie::searchFieldLane(
    std::shared_ptr<FieldSearchTrieNode> &fNode, std::shared_ptr<SNode> &node,
    std::vector<std::shared_ptr<PreplayResult>> &fieldLaneRounds, bool &ok,
    std::shared_ptr<FieldSearchTrieNode> fStart, std::shared_ptr<SNode> nStart,
    std::shared_ptr<ExecEnv> env, std::shared_ptr<RegisterFile> registers,
    std::shared_ptr<RegisterFile> accountHistory,
    std::shared_ptr<RegisterFile> accountValHistory,
    std::shared_ptr<RegisterFile> fieldHistory,
    std::shared_ptr<TraceStatus> traceStatus) {
  assert(fStart);
  ok = false;
  auto noOvermatching = true;
  std::shared_ptr<RegisterFile> registerSnapshotToApply;
  fNode = fStart;
  node = nStart;
  while (1) {
    auto beforeNode = node;
    if (!noOvermatching && fNode->isLoad) {
      if (DEBUG_TRACER) assert(fNode->lRNode->op->isLoadOp);
      auto newAccount = false;
      auto aVId = fNode->lRNode->FastGetOrLoadAccountValueID(
          env, fNode->addrLoc, accountHistory, accountValHistory, newAccount);
      if (!node->isANode) assert(!newAccount);
      if (newAccount) {
        traceStatus->accountReadCount++;
        if (!aVId) traceStatus->accountReadUnknownCount++;
      }
      std::shared_ptr<FieldNodeJumpDef> jd;
      if (aVId) {
        jd = fNode->GetAJumpDef(aVId);
        traceStatus->totalFieldLaneAJumps++;
        traceStatus->totalFieldLaneAJumpKeys++;
        if (!jd) traceStatus->totalAccountLaneFailedJumps++;
      }
      if (jd) {
        registerSnapshotToApply = jd->registerSnapshot;
        fieldHistory->AppendSegment(fNode->lRNode->fieldIndex,
                                    jd->fieldHistorySegment);
        fNode = jd->dest;
        node = fNode->lRNode;
      }
    }
    if (beforeNode == node) {
      auto fVId = fNode->lRNode->DispatchBasedFastLoadFieldValueID(
          env, fNode->addrLoc, fieldHistory);
      std::any fVal;
      if (!(node == nStart && node->op->isLoadOp)) {
        traceStatus->executedNodes++;
        traceStatus->executedInputNodes++;
        if (node->op->isReadOp) {
          traceStatus->executedChainInputNodes++;
        }
        traceStatus->fieldActualReadInputNodes++;
        if (!fVId) {
          traceStatus->fieldReadUnknownCount++;
          if (node->op->isReadOp) {
            traceStatus->chainReadUnknownCount++;
          }
        }
      }
      std::shared_ptr<FieldNodeJumpDef> jd;
      if (fVId) {
        jd = fNode->GetFJumpDef(fVId);
        traceStatus->totalFieldLaneFJumps++;
        traceStatus->totalFieldLaneFJumpKeys++;
        if (!jd) {
          traceStatus->totalFieldLaneFailedFJumps++;
        }
      }
      if (!jd) {
        fVal = fNode->lRNode->FastGetFVal(fNode->addrLoc, env);
        if (registerSnapshotToApply) {
          registers->ApplySnapshot(registerSnapshotToApply);
        }
        registers->AppendRegister(node->outputRegisterIndex, fVal);
        node = fNode->exit_;
        break;
      } else {
        registerSnapshotToApply = jd->registerSnapshot;
        fNode = jd->dest;
        node = fNode->lRNode;
      }
      if (fNode->isStore) {
        fieldLaneRounds = fNode->rounds;
        registers->ApplySnapshot(registerSnapshotToApply);
      }
      ok = true;
      break;
    }
  }
  return;
}
//
std::any GetStatementOutputVal(std::shared_ptr<Statement> s,
                               std::shared_ptr<RegisterFile> registers,
                               std::map<uint32_t, uint> registerMapping) {
  std::any val;
  if (registers && s->output && !s->output->IsConst()) {
    auto rid = registerMapping[s->output->id];
    std::cout << "return register->Get(rid), rid = " << rid << std::endl;
    return registers->Get(rid);
  } else {
    std::cout << "return s->output->val, output->id: " << s->output->id
              << std::endl;
    if (s->output->id == 28)
      std::cout << std::any_cast<std::shared_ptr<MultiTypedValue>>(
                       s->output->val)
                       ->GetCacheKey()
                << std::endl;
    return s->output->val;
  }
}
std::shared_ptr<MultiTypedValue> GetStatementOutputMultiTypeVal(
    std::shared_ptr<Statement> s, std::shared_ptr<RegisterFile> registers,
    std::map<uint32_t, uint> registerMapping) {
  return std::any_cast<std::shared_ptr<MultiTypedValue>>(
      GetStatementOutputVal(s, registers, registerMapping));
}
std::any GetStatementInputVal(std::shared_ptr<Statement> s, int inputIndex,
                              std::shared_ptr<RegisterFile> registers,
                              std::map<uint32_t, uint> registerMapping) {
  std::any val;
  if (registers && !s->inputs[inputIndex]->IsConst()) {
    auto rid = registerMapping[s->inputs[inputIndex]->id];
    return registers->Get(rid);
  } else
    return s->inputs[inputIndex]->val;
}
std::shared_ptr<MultiTypedValue> GetStatementInputMultiTypeVal(
    std::shared_ptr<Statement> s, int inputIndex,
    std::shared_ptr<RegisterFile> registers,
    std::map<uint32_t, uint> registerMapping) {
  return std::any_cast<std::shared_ptr<MultiTypedValue>>(
      GetStatementInputVal(s, inputIndex, registers, registerMapping));
}

std::any AccountValueToID(ReuseTracerInfo field) {
  if (field == Coinbase)
    return std::shared_ptr<std::map<evmc::address, uint>>();
  else if (field == Timestamp || field == Difficulty || field == GasLimit)
    return std::make_shared<std::map<uint64_t, uint>>();
  else if (field == Blockhash)
    return std::make_shared<std::map<evmc::bytes32, uint>>();
  else if (field == Exist || field == Empty || field == CodeHash ||
           field == Storage || field == CommittedStorage || field == Nonce ||
           field == CodeSize || field == Code) {
    return std::make_shared<std::map<std::string, uint>>();
  }
  std::cout << "Error: Wrong field " << field << std::endl;
  exit(-1);
  return ReuseTracerInfo{0};
}

std::any FieldValueToID(ReuseTracerInfo field) {
  if (field == Coinbase)
    return std::make_shared<std::map<evmc::address, uint>>();
  if (field == Timestamp || field == Number || field == Difficulty ||
      field == GasLimit || field == Nonce || field == CodeSize)
    return std::make_shared<std::map<uint64_t, uint>>();
  if (field == Blockhash || field == Balance || field == CodeHash ||
      field == Storage || field == CommittedStorage)
    return std::make_shared<std::map<evmc::bytes32, uint>>();
  if (field == Exist || field == Empty)
    return std::make_shared<std::map<bool, uint>>();
  if (field == Code) return std::make_shared<std::map<std::string, uint>>();
  std::cout << "Error: Wrong field " << field << std::endl;
  exit(-1);
  return ReuseTracerInfo{0};
}

void GetDepsKey(std::vector<uint> depIndices,
                std::shared_ptr<RegisterFile> history, std::string &key,
                bool &ok) {
  key = "";
  for (auto index : depIndices) {
    auto vId = std::any_cast<std::shared_ptr<uint>>(history->Get(index));
    if (*vId == 0) {
      key = "";
      ok = false;
      return;
    } else {
      key += std::to_string(*vId) + "#";
    }
  }
  ok = true;
  return;
}
std::string GetValsKey(std::vector<uint> valRegisterIds,
                       std::shared_ptr<RegisterFile> registers) {
  std::string res = "";
  for (auto rid : valRegisterIds) {
    auto v = registers->Get(rid);
    auto name_ = v.type().name();
    if (!strcmp(name_, "St10shared_ptrIN4intx4uintILj256EEEE")) {
      std::cout << "Error: Should never see raw uint256." << std::endl;
      exit(-1);
    } else if (!strcmp(name_, "St10shared_ptrIN8silkworm15MultiTypedValueEE"))
      res += std::any_cast<std::shared_ptr<MultiTypedValue>>(v)->GetCacheKey() +
             "#";
    else if (!strcmp(name_,
                     "St10shared_ptrINSt7__cxx1112basic_stringIhSt11char_"
                     "traitsIhESaIhEEEE"))
      res += std::string(
                 (char *)(std::any_cast<std::shared_ptr<Bytes>>(v)->data())) +
             "#";
    else if (!strcmp(name_, "St10shared_ptrImE"))
      res += std::to_string(*std::any_cast<std::shared_ptr<uint64_t>>(v)) + "#";
    else {
      std::cout << "Error: Unknown val types " << name_ << std::endl;
      exit(-1);
    }
  }
  return res;
}
void AssertAAMapEqual(std::map<uint, std::any> a, std::map<uint, std::any> b) {
  assert(a.size() == b.size());
  for (auto it : a) {
    assert(b.count(it.first));
    assert(!strcmp(it.second.type().name(), b[it.first].type().name()));
    assert(it.second == b[it.first]);
  }
}
void AssertUArrayEqual(std::vector<uint> a, std::vector<uint> b) {
  assert(a.size() == b.size());
  for (size_t i = 0; i < a.size(); i++) assert(a[i] == b[i]);
}

void AssertADMapEqual(std::map<uint, std::vector<uint>> a,
                      std::map<uint, std::vector<uint>> b) {
  assert(a.size() == b.size());
  for (auto it : a) {
    assert(b.count(it.first));
    AssertUArrayEqual(it.second, b[it.first]);
  }
}
void AssertUUMapEqual(std::map<uint, uint> a, std::map<uint, uint> b) {
  assert(a.size() == b.size());
  for (auto it : a) {
    assert(b.count(it.first));
    assert(it.second == b[it.first]);
  }
}
void _removeRound(std::vector<std::shared_ptr<PreplayResult>> rounds,
                  uint64_t roundID_) {
  auto i = 0;
  for (auto round : rounds) {
    if (round && round->roundID == roundID_) {
      rounds[i] = nullptr;
      return;
    }
    i++;
  }
}
std::string GetGuardKey(std::any a) {
  auto t = a.type().name();
  if (!strcmp(t, "St10shared_ptrIN4intx4uintILj256EEEE")) {
    std::cout << "Error: Should never see raw uint256." << std::endl;
    exit(-1);
  } else if (!strcmp(t, "St10shared_ptrIN8silkworm15MultiTypedValueEE"))
    return std::any_cast<std::shared_ptr<MultiTypedValue>>(a)->GetCacheKey();
  else if (!strcmp(t,
                   "St10shared_ptrINSt7__cxx1112basic_stringIhSt11char_"
                   "traitsIhESaIhEEEE")) {
    auto b = std::any_cast<std::shared_ptr<Bytes>>(a);
    auto len = b->length();
    auto data = b->data();
    std::string out(len * 2 + 2, '\0');
    static const char *kHexDigits{"0123456789abcdef"};
    char *dest{&out[0]};
    *dest++ = '0';
    *dest++ = 'x';
    for (int i = 0; i < (int)len; i++) {
      *dest++ = kHexDigits[data[i] >> 4];
      *dest++ = kHexDigits[data[i] & 0x0f];
    }
    return std::string(out);
  } else if (!strcmp(t, "St10shared_ptrImE"))
    return std::to_string(*std::any_cast<std::shared_ptr<uint64_t>>(a));
  else if (!strcmp(t, "St10shared_ptrIbE"))
    return (*std::any_cast<std::shared_ptr<bool>>(a)) ? "true" : "false";
  else if (!strcmp(t, "St10shared_ptrIN4evmc7bytes32EE")) {
    auto data = (*std::any_cast<std::shared_ptr<evmc::bytes32>>(a)).bytes;
    std::string out(32 * 2 + 2, '\0');
    static const char *kHexDigits{"0123456789abcdef"};
    char *dest{&out[0]};
    *dest++ = '0';
    *dest++ = 'x';
    for (int i = 0; i < 32; i++) {
      *dest++ = kHexDigits[data[i] >> 4];
      *dest++ = kHexDigits[data[i] & 0x0f];
    }
    return std::string(out);
  } else if (!strcmp(t, "St10shared_ptrIjE"))
    return std::to_string(*std::any_cast<std::shared_ptr<uint32_t>>(a));
  else if (!strcmp(t, "St10shared_ptrIiE"))
    return std::to_string(*std::any_cast<std::shared_ptr<int>>(a));
  else if (!strcmp(t,
                   "St10shared_ptrINSt7__cxx1112basic_stringIcSt11char_"
                   "traitsIcESaIcEEEE"))
    return *std::any_cast<std::shared_ptr<std::string>>(a);
  else
    return "";
}
std::shared_ptr<PreplayResult> GetFirstNonEmptyRound(
    std::vector<std::shared_ptr<PreplayResult>> rounds) {
  if (rounds.size() == 0) {
    std::cout << "Error: Rounds should never be empty." << std::endl;
    exit(-1);
  }

  for (auto round : rounds) {
    if (round) return round;
  }
  std::cout << "Error: Should never reach here." << std::endl;
  exit(-1);
  return nullptr;
}
std::vector<uint> GetOpJumpKey(std::shared_ptr<RegisterFile> rf,
                               std::vector<uint> indices, bool &ok) {
  auto i = 0;
  std::vector<uint> key(10, 0);
  for (auto index : indices) {
    auto v = std::any_cast<uint>(rf->Get(index));
    if (v == 0) {
      ok = false;
      return key;
    }
    key[i++] = v;
  }
  ok = false;
  return key;
}
// TraceTrieSearchResult
TxResIDMap TraceTrieSearchResult::ApplyStores(
    std::shared_ptr<TxPreplay> txPreplay,
    std::shared_ptr<TraceStatus> traceStatus, bool noOvermatching) {
  assert(node->op->isStoreOp);
  auto resMap = applyWObjects(txPreplay, noOvermatching);
  traceStatus->accountWrittenCount =
      static_cast<uint64_t>(accountIndexToAppliedWObject.size());
  for (auto n = node; n->next; n = n->next) {
    if (n->op->IsVirtual()) continue;
    if (!n->next) {
      traceStatus->hitPathId = n;
    }
    if (!n->op->IsLog()) {
      traceStatus->totalNodes++;
      traceStatus->fieldPotentialWrittenCount++;
      auto aIndex = storeInfo->storeNodeIndexToAccountIndex[n->seq];
      assert(aIndex);
      if (accountIndexToAppliedWObject[aIndex]) continue;
      traceStatus->executedOutputNodes++;
      traceStatus->fieldActualWrittenCount++;
    } else {
      traceStatus->executedNodes++;
    }
    n->Execute(env, registers);
  }
  return resMap;
}
TxResIDMap TraceTrieSearchResult::_ApplyStores(
    std::shared_ptr<TxPreplay> txPreplay,
    std::shared_ptr<TraceStatus> traceStatus, bool noOvermatching) {
  switch (traceStatus->traceHitType) {
    case AllDepHit:
      // pass
      std::cout << "PASS AllDepHit" << std::endl;
      break;
    case PartialHit:
      // pass
      std::cout << "PASS PartialHit" << std::endl;
      break;
    case AllDetailHit:
      // pass
      std::cout << "PASS AllDetailHit" << std::endl;
      break;
    case OpHit:
      return ApplyStores(txPreplay, traceStatus, noOvermatching);
    default:
      std::cout << "Error: Unknown trace hit type " << traceStatus->traceHitType
                << std::endl;
      exit(-1);
  }
  return ApplyStores(txPreplay, traceStatus, noOvermatching);
}
TxResIDMap TraceTrieSearchResult::applyWObjects(
    std::shared_ptr<TxPreplay> txPreplay, bool noOvermatching) {
  assert(accountIndexToAppliedWObject.size() == 0);
  accountIndexToAppliedWObject = env->GetNewAIdToApplied();
  auto accountLaneHit = (accountLaneRounds.size() > 0);
  auto rounds = accountLaneRounds;
  auto resMap = env->GetNewResMap();
  for (auto si : storeInfo->storeAccountIndices) {
    auto addr = getAddress(si);
    resMap[addr] = std::make_shared<TxResID>();
    if (!noOvermatching) {
      auto aVId = getAVId(si);
      if (aVId) {
        if (!accountLaneHit) {
          auto ar = storeInfo->storeAccountIndexToAVIdToRoundMapping[si];
          auto rm = ar[aVId];
          if (!rm) continue;
          rounds = getMatchedRounds(si, rounds, rm, aVId);
        }
        if (rounds.size() == 0) continue;
        applyObjectInRounds(txPreplay, rounds, addr, resMap, si, aVId);
      }
    }
  }
  return resMap;
}
evmc::address TraceTrieSearchResult::getAddress(uint si) {
  evmc::address addr{};
  auto addrOrRId = storeInfo->accountIndexToAddressOrRId[si];
  auto t = addrOrRId.type().name();
  if (!strcmp(t, "j")) {
    addr = std::any_cast<std::shared_ptr<MultiTypedValue>>(
               registers->Get(std::any_cast<uint>(addrOrRId)))
               ->GetAddress();
  } else if (!strcmp(t, "N4evmc7addressE")) {
    addr = std::any_cast<evmc::address>(addrOrRId);
  } else {
    std::cout << "Error: Unknown type " << t << std::endl;
    exit(-1);
  }
  return addr;
}
uint TraceTrieSearchResult::getAVId(uint si) {
  return std::any_cast<uint>(accountHistory->Get(si));
}
std::vector<std::shared_ptr<PreplayResult>>
TraceTrieSearchResult::getMatchedRounds(
    uint si, std::vector<std::shared_ptr<PreplayResult>> rounds,
    std::shared_ptr<RoundMapping> rm, uint aVId) {
  auto accountDeps = storeInfo->storeAccountIndexToStoreAccountDependencies[si];
  auto dok = false;
  std::string dk = "";
  GetDepsKey(accountDeps, accountHistory, dk, dok);
  rounds.clear();
  if (dok) {
    rounds = rm->accountDepsToRounds[dk];
  }
  if (rounds.size() == 0) {
    auto fieldDeps = storeInfo->storeAccountIndexToStoreFieldDependencies[si];
    std::string fk = "";
    auto fok = false;
    GetDepsKey(fieldDeps, fieldHistory, fk, fok);
    if (fok) {
      rounds = rm->fieldDepsToRounds[fk];
    }
  }
  if (rounds.size() == 0) {
    auto varIndices = storeInfo->storeAccountIndexToStoreVarRegisterIndices[si];
    auto vk = GetValsKey(varIndices, registers);
    rounds = rm->storeValuesToRounds[vk];
  }
  return rounds;
}
void TraceTrieSearchResult::applyObjectInRounds(
    std::shared_ptr<TxPreplay> txPreplay,
    std::vector<std::shared_ptr<PreplayResult>> rounds, evmc::address addr,
    std::map<evmc::address, std::shared_ptr<TxResID>> resMap, uint si,
    uint aVId) {
  auto isAccountChangeSet = false;
  auto roundCount = rounds.size();
  for (int i = roundCount - 1; i >= 0; i--) {
    auto round = rounds[i];
    if (round) {
      if (!isAccountChangeSet) {
        if (!round->accChanges.count(addr)) {
          std::cout << "Error: accChanges should has key " << to_hex(addr)
                    << std::endl;
          exit(-1);
        }
        auto changed = round->accChanges[addr];
        resMap[addr] = changed;
        isAccountChangeSet = true;
        break;
      }
    }
  }
  return;
}
}  // namespace silkworm
