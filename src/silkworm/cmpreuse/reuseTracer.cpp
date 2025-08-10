#include "reuseTracer.hpp"

#include <sys/types.h>

#include <cstdint>
#include <memory>

#include "evmc/evmc.hpp"
#include "silkworm/cmpreuse/cmptypes/types.hpp"
#include "silkworm/cmpreuse/reuseTracer.hpp"
#include "silkworm/cmpreuse/reuseTracerOpFuncs.hpp"
#include "silkworm/cmpreuse/reuseTracerOps.hpp"
#include "silkworm/cmpreuse/reuseTracerTypes.hpp"
#include "silkworm/cmpreuse/traceTrie.hpp"
#include "silkworm/types/bloom.hpp"

namespace silkworm {
std::string GetCacheKey(std::any val, evmc_revision rev);
uint8_t *input_data_ = new uint8_t[1000];
void ReuseTracer::on_execution_start(evmc_revision rev, const evmc_message &msg,
                                     evmone::bytes_view code) noexcept {
  rev_ = rev;
  txFrom =
      ConstVarWithName(std::make_shared<evmc::address>(msg.sender), "txFrom");
  txTo =
      ConstVarWithName(std::make_shared<evmc::address>(msg.recipient), "txTo");
  // // txGasPrice_Uint256 =
  txValue = ConstVarWithName(std::make_shared<intx::uint256>(0), "txValue");
  txGas_uint64 =
      ConstVarWithName(std::make_shared<int64_t>(msg.gas), "txGasLimit");
  // txData_byteArray =
  //     ConstVarWithName(std::make_shared<evmone::bytes_view>(code), "txData");
  for (int i = 0; i < static_cast<int>(msg.input_size); i++)
    input_data_[i] = msg.input_data[i];
  std::any a = std::make_shared<uint8_t *>(input_data_);
  std::cout << a.type().name() << std::endl;
  txData_byteArray =
      ConstVarWithName(std::make_shared<uint8_t *>(input_data_), "txData");
  PushCallFrame(std::make_shared<TracerCallFrame>(this, txFrom, txTo, txTo,
                                                  txValue, txData_byteArray));
  returnData = ByteArray_Empty;
  receipt = nullptr;
  roundID = cmpreuse->mSRACache->NewRoundID();
  txHash = statedb.get_code_hash(msg.recipient);
  tx->txHash = std::make_shared<evmc::bytes32>(txHash);
  tx->gas = std::make_shared<uint64_t>(msg.gas);
  if (header.base_fee_per_gas.has_value())
    tx->gasPrice =
        std::make_shared<intx::uint256>(header.base_fee_per_gas.value());
  else
    tx->gasPrice = nullptr;
  tx->value =
      std::make_shared<intx::uint256>(intx::be::load<intx::uint256>(msg.value));
  tx->to = std::make_shared<evmc::address>(msg.recipient);
  cmpreuse->PreplayTransaction(receipt, statedb, header, header.gas_used,
                               roundID, msg, *tx);
}
void ReuseTracer::on_instruction_start(
    uint32_t offset, const intx::uint256 *stack_top, int stack_height,
    const evmone::ExecutionState &state,
    const IntraBlockState &intra_block_state) noexcept {
  const uint8_t Opcode = *(state.code.data() + offset);
  currentPC = offset + 1;
  OpCount++;
  pc_stack_.push_back(offset);
  auto Opcode_ = (int)Opcode;
  CallTraceMethod((evmc_opcode)Opcode, state);
  memory_size_stack_[offset] = state.memory.size();
}

void ReuseTracer::on_execution_end(
    const evmc_result &result,
    const IntraBlockState &intra_block_state) noexcept {
  execution_end_called_ = true;
  MarkCompletedTrace(false);
  result_ = {result.status_code,
             static_cast<uint64_t>(result.gas_left),
             {result.output_data, result.output_size}};
  auto stats = Statements;
  auto totalEVMOpCount = OpCount;
  specializationStats->TotalEVMOpCount = totalEVMOpCount;
  auto trace = std::make_shared<STrace>(stats, specializationStats);
  trace->ComputeDepAndJumpInfo();
  auto rwrecord = trace->GenerateRWRecord(statedb, nullptr);
  auto wState = rwrecord->wState;
  std::cout << "EXECUTION END  wState size: " << wState.size() << std::endl;
  if (wState.size()) {
    auto storage__ = wState.begin()->second->dirtyStorage;
    std::cout << "dirtyStorage size: " << storage__.size() << std::endl;
    for (auto it : storage__) {
      std::cout << "Address: " << to_hex(it.first)
                << "\nValue: " << to_hex(it.second) << "\n"
                << std::endl;
    }
  }
  auto readDeps = rwrecord->readDetail->readAddressAndBlockSeq;
  auto registermapping = trace->RAlloc;
  auto highestIndex = trace->RegisterFileSize;
  auto curTxRes = std::make_shared<TxResID>(txHash, roundID);
  auto accChanges = std::map<evmc::address, std::shared_ptr<TxResID>>();
  for (auto it : rwrecord->wState) {
    accChanges[it.first] = curTxRes;
    statedb.accountDeps[it.first] = curTxRes;
  }
  auto reuseStatus = std::make_shared<ReuseStatus>();
  reuseStatus->baseStatus = NoPreplay;
  receipt = std::make_shared<Receipt>();
  receipt->success = result.status_code == EVMC_SUCCESS;
  receipt->logs = statedb.logs();
  receipt->bloom = logs_bloom(receipt->logs);

  cmpreuse->setAllResults(reuseStatus, roundID, tx, receipt, rwrecord,
                          accChanges, readDeps, trace);
}

void ReuseTracer::on_precompiled_run(
    const evmc_result & /*result*/, int64_t /*gas*/,
    const IntraBlockState & /*intra_block_state*/) noexcept {}
void ReuseTracer::on_reward_granted(
    const CallResult & /*result*/,
    const IntraBlockState & /*intra_block_state*/) noexcept {}

bool ReuseTracer::execution_start_called() const {
  return execution_start_called_;
}
bool ReuseTracer::execution_end_called() const { return execution_end_called_; }
const Bytes &ReuseTracer::bytecode() const { return bytecode_; }
const evmc_revision &ReuseTracer::rev() const { return rev_; }
const evmc_message &ReuseTracer::msg() const { return msg_; }
const std::vector<uint32_t> &ReuseTracer::pc_stack() const { return pc_stack_; }
const std::map<uint32_t, std::size_t> &ReuseTracer::memory_size_stack() const {
  return memory_size_stack_;
}
const std::map<uint32_t, evmc::bytes32> &ReuseTracer::storage_stack() const {
  return storage_stack_;
}
const CallResult &ReuseTracer::result() const { return result_; }

//
std::shared_ptr<TracerCallFrame> ReuseTracer::PeekCallFrame() {
  return callFrameStack[callFrameStack.size() - 1];
}
std::shared_ptr<TracerCallFrame> ReuseTracer::CF() { return PeekCallFrame(); }
std::shared_ptr<TracerStack> ReuseTracer::Stack() { return CF()->stack; }
std::shared_ptr<evmone::Memory> ReuseTracer::Mem_() { return CF()->memory; }
std::shared_ptr<Variable> ReuseTracer::Pop() { return Stack()->pop(); }
void ReuseTracer::Push(std::shared_ptr<Variable> v) {
  auto type_name = v->val.type().name();
  if (strcmp(type_name, "St10shared_ptrIN8silkworm15MultiTypedValueEE") != 0) {
    std::cout << "Error: Wrong push type " << type_name << std::endl;
    exit(-1);
  }
  Stack()->push(v);
}
void ReuseTracer::PushCallFrame(std::shared_ptr<TracerCallFrame> cf) {
  callFrameStack.emplace_back(cf);
}
std::shared_ptr<TracerCallFrame> ReuseTracer::PopCallFrame() {
  auto cf = PeekCallFrame();
  callFrameStack.pop_back();
  return cf;
}
int ReuseTracer::GetStackSize() { return CF()->stack->len(); }
std::shared_ptr<intx::uint256> ReuseTracer::GetTopStack() {
  auto stack = CF()->stack;
  if (stack->len() == 0)
    return nullptr;
  else
    return stack->Back(0)->Uint256();
}
void ReuseTracer::StartNewCall(std::shared_ptr<Variable> caller,
                               std::shared_ptr<Variable> contract,
                               std::shared_ptr<Variable> codeAddr,
                               std::shared_ptr<Variable> value,
                               std::shared_ptr<Variable> input) {
  PushCallFrame(std::make_shared<TracerCallFrame>(this, caller, contract,
                                                  codeAddr, value, input));
}
void ReuseTracer::MarkUnimplementedOp() { EncounterUnimplementedCode = true; }
void ReuseTracer::MarkNotExternalTransfer() { IsExternalTransfer = false; }
void ReuseTracer::MarkCompletedTrace(bool failed) {
  auto v = Bool_false;
  if (failed) v = Bool_true;
  Trace(OP_StoreFailed, true, nullptr, {v});
  IscompleteTrace = true;
}
std::shared_ptr<Variable> ReuseTracer::VarWithName(std::any val,
                                                   std::string name) {
  Variable v;
  v.val = CreateMultiTypedValueIfNeed(val, nullptr);
  v.constant = false;
  v.id = valueCounter++;
  v.customNamePart = name;
  v.tracer = this;
  v.guardedConstant = false;
  return std::make_shared<Variable>(v);
}
std::shared_ptr<Variable> ReuseTracer::ConstVarWithName(std::any val,
                                                        std::string name) {
  val = CreateMultiTypedValueIfNeed(val, nullptr);
  std::string key = GetCacheKey(val, rev_);
  if (key.size() == 0) {
    std::cout << "Error: Key should never be nil!" << std::endl;
    exit(-1);
  }
  auto it = cachedConstants.find(key);
  if (it == cachedConstants.end()) {
    auto cached = VarWithName(val, name);
    cached->constant = true;
    cachedConstants[key] = cached;
    return cached;
  } else
    return it->second;
}
std::shared_ptr<Statement> ReuseTracer::NewStatement(
    std::shared_ptr<OpDef> f, std::shared_ptr<Variable> outputVar,
    std::vector<std::shared_ptr<Variable>> inputVars) {
  return std::make_shared<Statement>(f, static_cast<uint64_t>(OpCount),
                                     outputVar, inputVars);
}
std::shared_ptr<Statement> ReuseTracer::AppendNewStatement(
    std::shared_ptr<OpDef> f, std::shared_ptr<Variable> outputVar,
    std::vector<std::shared_ptr<Variable>> inputVars) {
  auto s = NewStatement(f, outputVar, inputVars);
  Statements.emplace_back(s);
  if (f->IsGuard()) {
    auto guardType = inputVars[2]->GetValAsString();
    if (guardType == "path")
      specializationStats->PathGuardCount++;
    else if (guardType == "memDep")
      specializationStats->MemDependencyGuardCount++;
    else if (guardType == "stateDep")
      specializationStats->StateDependencyGuardCount++;
    else if (guardType == "gas")
      specializationStats->GasGuardCount++;
    else {
      std::cout << "Error: Unkonw guard type " << guardType << std::endl;
      exit(-1);
    }
  } else if (isGeneratingGasOp)
    s->IsGasOp = true;
  return s;
}
std::shared_ptr<Variable> ReuseTracer::Trace(
    std::shared_ptr<OpDef> f, bool output_is_null, std::any output,
    std::vector<std::shared_ptr<Variable>> inputVars) {
  return TraceWithName(f, output_is_null, output, "", inputVars);
}

std::string InferBaseNameFromInputs(
    std::shared_ptr<OpDef> f,
    std::vector<std::shared_ptr<Variable>> inputVars) {
  if (f->IsGuard()) {
    return inputVars[0]->customNamePart;
  }
  std::string result = "";
  for (auto i : inputVars) {
    if (i->customNamePart != "") {
      if (result == "") {
        result = i->customNamePart;
      } else
        return "";
    }
  }
  if (result != "" && result[result.size() - 1] != '#') {
    result += "#";
  }
  return result;
}

bool IsAllConstants(std::vector<std::shared_ptr<Variable>> inputVars) {
  for (auto i : inputVars) {
    if (!i->IsConst()) return false;
  }
  return true;
}

std::vector<std::any> GetInputValues(
    std::vector<std::shared_ptr<Variable>> inputVars,
    std::vector<std::any> valueBuffer) {
  if (valueBuffer.size() != 0) {
    std::cout << "Error: Buffer initial size should be zero!" << std::endl;
    exit(-1);
  }
  for (auto i : inputVars) {
    valueBuffer.emplace_back(i->val);
  }
  return valueBuffer;
}

std::shared_ptr<Variable> ReuseTracer::TraceWithName(
    std::shared_ptr<OpDef> f, bool output_is_null, std::any output,
    std::string outputVarNamePart,
    std::vector<std::shared_ptr<Variable>> inputVars) {
  if (f->isStoreOp) {
    if (!f->IsLog() && !f->IsVirtual()) {
      world->TWStore(f->config.variant, inputVars);
    }
    AppendNewStatement(f, nullptr, inputVars);
    return nullptr;
  }
  std::string cacheKey = "";
  if (f->isLoadOp) {
    auto outputVar = world->TWLoad(f->config.variant, inputVars);
    if (outputVar != nullptr) {
      specializationStats->EliminatedStateOpCount++;
      return outputVar;
    }
  } else if (f->isReadOp) {
    auto outputVar = GetCachedHeaderRead(f->config.variant, inputVars);
    if (outputVar != nullptr && f->name != "GetDataUint256") {
      specializationStats->EliminatedStateOpCount++;
      return outputVar;
    }
  } else {
    if (inputVars.size() == 0) {
      std::cout << "Error: No parameters!" << std::endl;
      exit(-1);
    }
    cacheKey.append(std::to_string(int(f->id)));
    for (auto i : inputVars) {
      cacheKey.append("-" + std::to_string(int(i->id)));
    }
    auto it = cachedConstants.find(cacheKey);
    if (it != cachedConstants.end()) {
      auto outputVar = it->second;
      if (!outputVar->IsConst()) {
        specializationStats->EliminatedDuplicatedOpCount++;
      } else {
        specializationStats->EliminatedConstantOpCount++;
      }
      return outputVar;
    }
  }
  if (output_is_null) {
    auto env = execEnv;
    execEnv->inputs.clear();
    env->inputs = GetInputValues(inputVars, execEnv->inputs);
    env->config = std::make_shared<OpConfig>(f->config);
    output = f->impFunc(env);
  }

  auto name = InferBaseNameFromInputs(f, inputVars) + outputVarNamePart;
  std::shared_ptr<Variable> outputVar;
  if (!f->isLoadOp && !f->isReadOp && !f->IsGuard() &&
      IsAllConstants(inputVars)) {
    outputVar = ConstVarWithName(output, name);
    NewStatement(f, outputVar, inputVars);
    specializationStats->EliminatedConstantOpCount++;
  } else {
    outputVar = VarWithName(output, name);
  }
  if (f->isLoadOp) {
    world->SetLoadValue(f->config.variant, outputVar, inputVars);
  } else if (f->isReadOp && f->name != "GetDataUint256") {
    SetCachedHeadRead(f->config.variant, outputVar, inputVars);
  } else if (f->IsGuard()) {
    outputVar->MarkGuardedConst();
  }
  if (!f->isLoadOp && !f->isReadOp) {
    if (cacheKey == "") {
      std::cout << "Error: Empty Cache Key!" << std::endl;
      exit(-1);
    }
    auto it = cachedConstants.find(cacheKey);
    if (it != cachedConstants.end()) {
      std::cout << "Error: Already cached computes!" << std::endl;
      exit(-1);
    }
    cachedComputes[cacheKey] = outputVar;
  }
  if (f->IsGuard() || !outputVar->IsConst()) {
    AppendNewStatement(f, outputVar, inputVars);
  }
  return outputVar;
  // return nullptr;
}
void ReuseTracer::guardBlockHashNum(std::shared_ptr<Variable> numVar) {
  if (guardedBlockHashNum[numVar])
    return;
  else
    guardedBlockHashNum[numVar] = true;
  auto num = (*(numVar->Uint256()))[0];
  if (hasNonConstBlockHashNum) {
    auto tmp = blockHashNumIDMVar->GetBlockHashNumID(numVar);
    auto ak = tmp->NGuard("block_num", "stateDep");
    if (*std::any_cast<std::shared_ptr<uint32_t>>(ak) == 0) {
      blockHashNumIDMVar = blockHashNumIDMVar->SetBlockHashNumID(
          numVar, numVar->tracer->ConstVarWithName(
                      numVar->id, "nID" + std::to_string(int(numVar->id))));
    }
  } else {
    if (numVar->IsConst()) {
      auto it = blockHashNumIDs->mapping.find(num);
      if (it == blockHashNumIDs->mapping.end()) {
        blockHashNumIDs->mapping[num] = numVar->id;
      }
    } else {
      // assert(blockHashNumIDMVar == nullptr);
      blockHashNumIDMVar =
          numVar->tracer->ConstVarWithName(blockHashNumIDs, "initNIDM");
      auto tmp = blockHashNumIDMVar->GetBlockHashNumID(numVar);
      auto ak = tmp->NGuard("block_num", "stateDep");
      if (*std::any_cast<std::shared_ptr<uint32_t>>(ak) == 0) {
        blockHashNumIDMVar = blockHashNumIDMVar->SetBlockHashNumID(
            numVar, numVar->tracer->ConstVarWithName(
                        numVar->id, "nID" + std::to_string(int(numVar->id))));
      }
      hasNonConstBlockHashNum = true;
    }
  }
}
std::shared_ptr<Variable> ReuseTracer::GetCachedHeaderRead(
    std::string variant, std::vector<std::shared_ptr<Variable>> vars) {
  auto key = variant;
  if (variant == "BlockHash") {
    guardBlockHashNum(vars[0]);
    auto tmp = *(vars[0]->Uint256());
    std::stringstream ss;
    for (auto i = 0; i < 4; i++) {
      std::string s = "";
      ss << tmp[i];
      ss >> s;
      key.append(s);
    }
  }
  return cachedHeaderRead[key];
}
void ReuseTracer::SetCachedHeadRead(
    std::string variant, std::shared_ptr<Variable> outputVar,
    std::vector<std::shared_ptr<Variable>> vars) {
  auto key = variant;
  if (variant == "BlockHash") {
    guardBlockHashNum(vars[0]);
    auto tmp = *(vars[0]->Uint256());
    std::stringstream ss;
    for (auto i = 0; i < 4; i++) {
      std::string s = "";
      ss << tmp[i];
      ss >> s;
      key.append(s);
    }
  }
  if (cachedHeaderRead[key] != nullptr) {
    std::cout << "Error: Should never set cache twice!" << std::endl;
    exit(-1);
  }
  cachedHeaderRead[key] = outputVar;
}
std::shared_ptr<Variable> ReuseTracer::traceOneOperandsOp(
    std::shared_ptr<OpDef> op) {
  auto xVar = Pop();
  auto r = Trace(op, true, nullptr, {xVar});
  Push(r);
  return r;
}
std::shared_ptr<Variable> ReuseTracer::traceTwoOperandsOp(
    std::shared_ptr<OpDef> op) {
  auto xVar = Pop();
  auto yVar = Pop();
  auto r = Trace(op, true, nullptr, {xVar, yVar});
  Push(r);
  return r;
}
std::shared_ptr<Variable> ReuseTracer::traceThreeOperandsOp(
    std::shared_ptr<OpDef> op) {
  auto xVar = Pop();
  auto yVar = Pop();
  auto zVar = Pop();
  auto r = Trace(op, true, nullptr, {xVar, yVar, zVar});
  Push(r);
  return r;
}
void ReuseTracer::CallTraceMethod(evmc_opcode opcode,
                                  const evmone::ExecutionState &state) {
  switch (opcode) {
    case OP_STOP: {
      returnData = ByteArray_Empty;
      specializationStats->EliminatedControlOpCount++;
      break;
    }
    case OP_ADD:
      traceTwoOperandsOp(OP_EVMAdd);
      break;
    case OP_MUL:
      traceTwoOperandsOp(OP_EVMMul);
      break;
    case OP_SUB:
      traceTwoOperandsOp(OP_EVMSub);
      break;
    case OP_DIV:
      traceTwoOperandsOp(OP_EVMDiv);
      break;
    case OP_SDIV:
      traceTwoOperandsOp(OP_EVMSdiv);
      break;
    case OP_MOD:
      traceTwoOperandsOp(OP_EVMMod);
      break;
    case OP_SMOD:
      traceTwoOperandsOp(OP_EVMSmod);
      break;
    case OP_ADDMOD:
      traceThreeOperandsOp(OP_EVMAddmod);
      break;
    case OP_MULMOD:
      traceThreeOperandsOp(OP_EVMMulmod);
      break;
    case OP_EXP:
      traceTwoOperandsOp(OP_EVMExp);
      break;
    case OP_SIGNEXTEND:
      traceTwoOperandsOp(OP_EVMSignExtend);
      break;
    case OP_LT:
      traceTwoOperandsOp(OP_EVMLt);
      break;
    case OP_GT:
      traceTwoOperandsOp(OP_EVMGt);
      break;
    case OP_SLT:
      traceTwoOperandsOp(OP_EVMSlt);
      break;
    case OP_SGT:
      traceTwoOperandsOp(OP_EVMSgt);
      break;
    case OP_EQ:
      traceTwoOperandsOp(OP_EVMEq);
      break;
    case OP_ISZERO:
      traceOneOperandsOp(OP_EVMIszero);
      break;
    case OP_AND:
      traceTwoOperandsOp(OP_EVMAnd);
      break;
    case OP_OR:
      traceTwoOperandsOp(OP_EVMOr);
      break;
    case OP_XOR:
      traceTwoOperandsOp(OP_EVMXor);
      break;
    case OP_NOT:
      traceOneOperandsOp(OP_EVMNot);
      break;
    case OP_BYTE:
      traceTwoOperandsOp(OP_EVMByte);
      break;
    case OP_SHL:
      traceTwoOperandsOp(OP_EVMSHL);
      break;
    case OP_SHR:
      traceTwoOperandsOp(OP_EVMSHR);
      break;
    case OP_SAR:
      traceTwoOperandsOp(OP_EVMSAR);
      break;
    case OP_KECCAK256: {
      auto offsetVar = Pop();
      auto sizeVar = Pop();
      auto i = static_cast<size_t>(*(offsetVar->Uint256()));
      auto s = static_cast<size_t>(*(sizeVar->Uint256()));
      auto w = static_cast<int64_t>((s + 31) / 32);
      auto m_ = &state.memory;
      auto data = (*m_).data();
      auto r = std::make_shared<intx::uint256>(
          intx::be::load<intx::uint256>(ethash::keccak256(&(data[i]), s)));
      auto val = CreateMultiTypedValueIfNeed(r, nullptr);
      auto key = GetCacheKey(val, rev_);
      auto name = InferBaseNameFromInputs(OP_Sha3, {offsetVar, sizeVar});
      auto ret = ConstVarWithName(r, name);
      NewStatement(OP_Sha3, ret, {offsetVar, sizeVar});
      specializationStats->EliminatedConstantOpCount++;
      Push(ret);
      break;
    }
    case OP_ADDRESS:
      Push(CF()->contractAddress);
      break;
    case OP_BALANCE: {
      auto slot = Pop();
      Push(slot->LoadBalance(nullptr));
      break;
    }
    case OP_ORIGIN:
      Push(txFrom);
      break;
    case OP_CALLER:
      Push(CF()->callerAddress);
      break;
    case OP_CALLVALUE:
      Push(CF()->value);
      break;
    case OP_CALLDATALOAD: {
      auto var = Pop();
      auto index = (*(var->Uint256()))[0];
      auto ret = std::make_shared<intx::uint256>(0);
      if (state.msg->input_size >= index) {
        ret.reset();
        auto begin = static_cast<size_t>(index);
        auto end = std::min(begin + 32, state.msg->input_size);
        uint8_t data[32] = {};
        for (size_t i = 0; i < (end - begin); i++) {
          data[i] = state.msg->input_data[begin + i];
        }
        ret = std::make_shared<intx::uint256>(
            intx::be::load<intx::uint256>(data));
      }
      std::cout << "OP_CALLDATALOAD: " << to_string(*ret) << std::endl;
      // Push(CF()->input->tracer->Trace(OP_GetDataUint256, false, ret,
      //                                 {CF()->input, var, Uint256_32}));

      Push(CF()->input->tracer->Trace(OP_GetDataUint256, true, nullptr,
                                      {CF()->input, var, Uint256_32}));
      break;
    }
    case OP_CALLDATASIZE: {
      uint64_t input_size = state.msg->input_size;
      auto ret = std::make_shared<intx::uint256>(input_size);
      Push(CF()->input->tracer->Trace(OP_LenByteArray, false, ret,
                                      {CF()->input}));
      break;
    }
    case OP_CALLDATACOPY: {
      auto mem_index = Pop();
      auto input_index = Pop();
      auto size = Pop();
      auto dst = static_cast<size_t>((*(mem_index->Uint256()))[0]);
      auto src = state.msg->input_size < (*(input_index->Uint256()))[0]
                     ? state.msg->input_size
                     : static_cast<size_t>((*(input_index->Uint256()))[0]);
      auto s = static_cast<size_t>((*(size->Uint256()))[0]);
      auto copy_size = std::min(s, state.msg->input_size - src);
      if (copy_size > 0)
        std::memcpy(&((*Mem_())[dst]), &state.msg->input_data[src], copy_size);

      if (s - copy_size > 0)
        std::memset(&((*Mem_())[dst + copy_size]), 0, s - copy_size);
      break;
    }
    case OP_CODESIZE: {
      auto ret = std::make_shared<intx::uint256>(state.code.size());
      Push(ConstVarWithName(ret, "codesize"));
      break;
    }
    case OP_CODECOPY: {
      auto mem_index = Pop();
      auto input_index = Pop();
      auto size = Pop();
      auto dst = static_cast<size_t>((*(mem_index->Uint256()))[0]);
      auto src = state.msg->input_size < (*(input_index->Uint256()))[0]
                     ? state.msg->input_size
                     : static_cast<size_t>((*(input_index->Uint256()))[0]);
      auto s = static_cast<size_t>((*(size->Uint256()))[0]);
      auto copy_size = std::min(s, state.msg->input_size - src);
      if (copy_size > 0)
        std::memcpy(&((*Mem_())[dst]), &state.code[src], copy_size);

      if (s - copy_size > 0)
        std::memset(&((*Mem_())[dst + copy_size]), 0, s - copy_size);
      break;
    }
    case OP_GASPRICE:
      Push(txGasPrice_Uint256);
      break;
    case OP_EXTCODECOPY:
      // PASS
      break;
    case OP_EXTCODESIZE:
      // PASS
      break;
    case OP_RETURNDATASIZE:
      // PASS
      break;
    case OP_RETURNDATACOPY:
      // PASS
      break;
    case OP_EXTCODEHASH:
      // PASS
      break;
    case OP_BLOCKHASH:
      // PASS
      break;
    case OP_COINBASE:
      // PASS
      break;
    case OP_TIMESTAMP:
      // PASS
      break;
    case OP_NUMBER:
      // PASS
      break;
    case OP_DIFFICULTY:
      // PASS
      break;
    case OP_GASLIMIT:
      // PASS
      break;
    case OP_CHAINID:
      // PASS
      break;
    case OP_SELFBALANCE:
      // PASS
      break;
    case OP_BASEFEE:
      // PASS
      break;
    case OP_POP:
      Pop();
      break;
    case OP_MLOAD: {
      auto offset = Pop();
      offset->NGuard("mem_offset", "memDep");
      auto index = offset->Uint64();
      auto r = intx::be::unsafe::load<intx::uint256>(
          &((*Mem_())[static_cast<size_t>(index)]));
      Push(ConstVarWithName(r, "MLoad"));
      break;
    }
    case OP_MSTORE: {
      auto mStart = Pop();
      auto val = Pop();
      mStart = mStart->NGuard("mem_offset", "memDep");
      auto index = (*(mStart->Uint256()))[0];
      TraceWithName(OP_Uint256To32Bytes, true, nullptr, "_32Bytes", {val});
      // Mem()->Set32(mStart, val);
      specializationStats->EliminatedMemOpCount++;
      intx::be::unsafe::store(&((*Mem_())[static_cast<size_t>(index)]),
                              *(val->Uint256()));
      break;
    }
    case OP_MSTORE8:
      // PASS
      break;
    case OP_SLOAD: {
      auto loc = Pop();
      auto val = CF()->contractAddress->LoadState(loc, nullptr);
      Push(val);
      break;
    }
    case OP_SSTORE: {
      auto loc = Pop();
      auto val = Pop();
      auto currentVar = CF()->contractAddress->LoadState(loc, nullptr);
      auto yValueHashVar = val;
      auto cmpReusult = currentVar->EqualUint256(yValueHashVar);
      cmpReusult->NGuard("gas_store", "gas");
      if (!cmpReusult->Bool()) {
        auto originalVar =
            CF()->contractAddress->LoadCommitedState(loc, nullptr);
        cmpReusult = originalVar->EqualUint256(currentVar);
        cmpReusult->NGuard("gas_store", "gas");
        if (cmpReusult->Bool()) {
          auto cmpReusult = originalVar->EqualUint256(Uint256_0);
          cmpReusult->NGuard("gas_store", "gas");
        }
      }
      CF()->contractAddress->tracer->Trace(OP_StoreState, true, nullptr,
                                           {CF()->contractAddress, loc, val});
      break;
    }
    case OP_JUMP: {
      auto pos = Pop();
      pos->NGuard("jump_pos", "path");
      specializationStats->EliminatedControlOpCount++;
      break;
    }
    case OP_JUMPI: {
      auto pos = Pop();
      auto cond = Pop();
      std::cout << cond->tracer->Statements.size() << std::endl;
      auto val = cond->tracer->Trace(OP_IszeroUint256, true, nullptr, {cond});
      std::cout << "IszeroUint256: "
                << std::any_cast<std::shared_ptr<MultiTypedValue>>(val->val)
                       ->GetCacheKey()
                << std::endl;
      std::cout << cond->tracer->Statements.size() << "\n" << std::endl;
      val = val->NGuard("jump_cond", "path");
      if ((*(val->Uint256()))[0] == 0) {
        pos->NGuard("jump_pos", "path");
      }
      specializationStats->EliminatedControlOpCount++;
      break;
    }
    case OP_PC: {
      Push(ConstVarWithName(std::make_shared<intx::uint256>(currentPC), "PC"));
      specializationStats->EliminatedControlOpCount++;
      break;
    }
    case OP_MSIZE:
      // PASS
      break;
    case OP_GAS:
      // PASS
      break;
    case OP_JUMPDEST:
      // DO NOTHING
      break;
    case OP_PUSH0:
      Push({});
      break;
    case OP_PUSH1: {
      auto val = (state.code.data()[currentPC] & 0xff);
      Push(ConstVarWithName(std::make_shared<intx::uint256>(val),
                            "push_" + std::to_string((int)currentPC)));
      break;
    }
    case OP_PUSH2: {
      auto val = (state.code.data()[currentPC] & 0xff);
      val = (val << 8) + (state.code.data()[currentPC + 1] & 0xff);
      Push(ConstVarWithName(std::make_shared<intx::uint256>(val),
                            "push_" + std::to_string((int)currentPC)));
      break;
    }
    case OP_PUSH3:
      // PASS
      break;
    case OP_PUSH4: {
      uint64_t value = 0;
      for (auto i = currentPC; i < currentPC + 4; i++) {
        value = (value << 8) + (state.code.data()[i] & 0xff);
      }
      Push(ConstVarWithName(std::make_shared<intx::uint256>(value),
                            "push_" + std::to_string((int)currentPC)));
      break;
    }
    case OP_PUSH5:
      // PASS
      break;
    case OP_PUSH6:
      // PASS
      break;
    case OP_PUSH7:
      // PASS
      break;
    case OP_PUSH8:
      // PASS
      break;
    case OP_PUSH9:
      // PASS
      break;
    case OP_PUSH10:
      // PASS
      break;
    case OP_PUSH11:
      // PASS
      break;
    case OP_PUSH12:
      // PASS
      break;
    case OP_PUSH13:
      // PASS
      break;
    case OP_PUSH14:
      // PASS
      break;
    case OP_PUSH15:
      // PASS
      break;
    case OP_PUSH16:
      // PASS
      break;
    case OP_PUSH17:
      // PASS
      break;
    case OP_PUSH18:
      // PASS
      break;
    case OP_PUSH19:
      // PASS
      break;
    case OP_PUSH20:
      // PASS
      break;
    case OP_PUSH21:
      // PASS
      break;
    case OP_PUSH22:
      // PASS
      break;
    case OP_PUSH23:
      // PASS
      break;
    case OP_PUSH24:
      // PASS
      break;
    case OP_PUSH25:
      // PASS
      break;
    case OP_PUSH26:
      // PASS
      break;
    case OP_PUSH27:
      // PASS
      break;
    case OP_PUSH28:
      // PASS
      break;
    case OP_PUSH29: {
      auto r = std::make_shared<intx::uint256>(0);
      size_t pc = currentPC;
      int i = pc;
      uint64_t value = 0;
      for (; i - pc < 5; i++) {
        value = (value << 8) + (state.code.data()[i] & 0xff);
      }
      (*r)[3] = value;
      for (int j = 2; j >= 0; j--) {
        value = 0;
        for (int k = 0; k < 8; k++, i++) {
          value = (value << 8) + (state.code.data()[i] & 0xff);
        }
        (*r)[j] = value;
      }
      Push(ConstVarWithName(r, "push_" + std::to_string((int)currentPC)));
      std::cout << "Push29: " << to_string(*r) << std::endl;
      break;
    }
    case OP_PUSH30:
      // PASS
      break;
    case OP_PUSH31:
      // PASS
      break;
    case OP_PUSH32:
      // PASS
      break;
    case OP_DUP1:
      CF()->stack->dup(1);
      break;
    case OP_DUP2:
      CF()->stack->dup(2);
      break;
    case OP_DUP3:
      CF()->stack->dup(3);
      break;
    case OP_DUP4:
      CF()->stack->dup(4);
      break;
    case OP_DUP5:
      CF()->stack->dup(5);
      break;
    case OP_DUP6:
      CF()->stack->dup(6);
      break;
    case OP_DUP7:
      CF()->stack->dup(7);
      break;
    case OP_DUP8:
      CF()->stack->dup(8);
      break;
    case OP_DUP9:
      CF()->stack->dup(9);
      break;
    case OP_DUP10:
      CF()->stack->dup(10);
      break;
    case OP_DUP11:
      CF()->stack->dup(11);
      break;
    case OP_DUP12:
      CF()->stack->dup(12);
      break;
    case OP_DUP13:
      CF()->stack->dup(13);
      break;
    case OP_DUP14:
      CF()->stack->dup(14);
      break;
    case OP_DUP15:
      CF()->stack->dup(15);
      break;
    case OP_DUP16:
      CF()->stack->dup(16);
      break;
    case OP_SWAP1:
      CF()->stack->swap(1);
      break;
    case OP_SWAP2:
      CF()->stack->swap(2);
      break;
    case OP_SWAP3:
      CF()->stack->swap(3);
      break;
    case OP_SWAP4:
      CF()->stack->swap(4);
      break;
    case OP_SWAP5:
      CF()->stack->swap(5);
      break;
    case OP_SWAP6:
      CF()->stack->swap(6);
      break;
    case OP_SWAP7:
      CF()->stack->swap(7);
      break;
    case OP_SWAP8:
      CF()->stack->swap(8);
      break;
    case OP_SWAP9:
      CF()->stack->swap(9);
      break;
    case OP_SWAP10:
      CF()->stack->swap(10);
      break;
    case OP_SWAP11:
      CF()->stack->swap(11);
      break;
    case OP_SWAP12:
      CF()->stack->swap(12);
      break;
    case OP_SWAP13:
      CF()->stack->swap(13);
      break;
    case OP_SWAP14:
      CF()->stack->swap(14);
      break;
    case OP_SWAP15:
      CF()->stack->swap(15);
      break;
    case OP_SWAP16:
      CF()->stack->swap(16);
      break;
    case OP_LOG0:
      // PASS
      break;
    case OP_LOG1:
      // PASS
      break;
    case OP_LOG2:
      // PASS
      break;
    case OP_LOG3:
      // PASS
      break;
    case OP_LOG4:
      // PASS
      break;
    case OP_CREATE:
      // PASS
      break;
    case OP_CALL:
      // PASS
      break;
    case OP_CALLCODE:
      // PASS
      break;
    case OP_RETURN:
      // PASS
      break;
    case OP_DELEGATECALL:
      // PASS
      break;
    case OP_CREATE2:
      // PASS
      break;
    case OP_STATICCALL:
      // PASS
      break;
    case OP_INVALID:
      // PASS
      break;
    case OP_REVERT: {
      auto offset = Pop();
      auto size = Pop();
      offset->NGuard("mem_offset", "memDep");
      size->NGuard("mem_size", "memDep");
      auto r = intx::be::unsafe::load<intx::uint256>(
          &((*Mem_())[static_cast<size_t>(offset->Uint64())]));
      returnData = ConstVarWithName(r, "returnData");
      break;
    }
    case OP_SELFDESTRUCT:
      // PASS
      break;
    default:
      break;
  }
}
// MultiTypeValue
std::shared_ptr<MultiTypedValue> NewUint256Value(
    std::shared_ptr<intx::uint256> v, std::shared_ptr<ExecEnv> env) {
  std::shared_ptr<MultiTypedValue> ret;
  if (env == nullptr)
    ret = std::make_shared<MultiTypedValue>();
  else
    ret = env->GetNewValue();
  ret->Uint256 = v;
  ret->Typeid = VTUint256;
  return ret;
}
std::shared_ptr<MultiTypedValue> NewAddressValue(evmc::address addr,
                                                 std::shared_ptr<ExecEnv> env) {
  std::shared_ptr<MultiTypedValue> ret;
  if (env == nullptr)
    ret = std::make_shared<MultiTypedValue>();
  else
    ret = env->GetNewValue();
  ret->Addr = std::make_shared<evmc::address>(addr);
  ret->Typeid = VTAddress;
  return ret;
}
std::shared_ptr<MultiTypedValue> NewHashValue(evmc::bytes32 hash,
                                              std::shared_ptr<ExecEnv> env) {
  std::shared_ptr<MultiTypedValue> ret;
  if (env == nullptr)
    ret = std::make_shared<MultiTypedValue>();
  else
    ret = env->GetNewValue();
  ret->Hash = std::make_shared<evmc::bytes32>(hash);
  ret->Typeid = VTHash;
  return ret;
}

inline std::string hex(uint8_t b) noexcept {
  static constexpr auto hex_chars = "0123456789abcdef";
  return {hex_chars[b >> 4], hex_chars[b & 0xf]};
}

std::string decode_(evmone::bytes_view bytecode, evmc_revision rev) {
  auto s = std::string{"bytecode{}"};
  const auto names = evmc_get_instruction_names_table(rev);
  for (auto it = bytecode.begin(); it != bytecode.end(); ++it) {
    const auto opcode = *it;
    if (const auto name = names[opcode]; name) {
      s += std::string{" + OP_"} + name;
      // if (opcode >= OP_PUSH1 && opcode <= OP_PUSH32) {
      //     const auto push_data_start = it + 1;
      //     const auto push_data_size = std::min(
      //         static_cast<std::size_t>(opcode - OP_PUSH1 + 1),
      //         static_cast<std::size_t>(bytecode.end() -
      //         push_data_start));
      //     if (push_data_size != 0) {
      //         s += " + \"" +
      //              hex(static_cast<uint8_t>(
      //                  {&*push_data_start, push_data_size})) +
      //              '"';
      //         it += push_data_size;
      //     }
      // }
    } else
      s += " + \"" + hex(opcode) + '"';
  }

  return s;
}

std::string GetCacheKey(std::any val, evmc_revision rev) {
  auto type_name = val.type().name();
  if (strcmp(type_name, "St10shared_ptrIN4intx4uintILj256EEEE") == 0) {
    std::cout << "Error: Should not see big int directly!" << std::endl;
    exit(-1);
  } else if (strcmp(type_name,
                    "St10shared_ptrINSt7__cxx1112basic_"
                    "stringIhSt11char_traitsIhESaIhEEEE") == 0)
    return std::string("[]") +
           std::string(
               (char *)((*std::any_cast<std::shared_ptr<Bytes>>(val)).data()));
  else if (strcmp(type_name,
                  "St10shared_ptrINSt7__cxx1112basic_"
                  "stringIcSt11char_traitsIcESaIcEEEE") == 0)
    return std::string("str").append(
        *std::any_cast<std::shared_ptr<std::string>>(val));
  else if (strcmp(type_name,
                  "NSt7__cxx1112basic_stringIcSt11char_traitsIcESaIcEEE") == 0)
    return std::string("str").append(std::any_cast<std::string>(val));
  else if (strcmp(type_name, "St10shared_ptrIN8silkworm15MultiTypedValueEE") ==
           0)
    return std::any_cast<std::shared_ptr<MultiTypedValue>>(val)->GetCacheKey();
  else if (strcmp(type_name, "St10shared_ptrIPKhE") == 0)
    return std::string("[]") +
           std::string(
               (char *)(*std::any_cast<std::shared_ptr<const uint8_t *>>(val)));
  else if (strcmp(type_name, "St10shared_ptrIPhE") == 0)
    return std::string("[]") +
           std::string(
               (char *)(*std::any_cast<std::shared_ptr<uint8_t *>>(val)));
  else if (strcmp(type_name, "St10shared_ptrIbE") == 0)
    return std::string("bool") + ((*std::any_cast<std::shared_ptr<bool>>(val))
                                      ? std::string("true")
                                      : std::string("false"));
  else if (strcmp(type_name, "St10shared_ptrIlE") == 0)
    return "int64_t_" +
           std::to_string(*std::any_cast<std::shared_ptr<int64_t>>(val));
  else if (strcmp(type_name,
                  "St10shared_ptrISt17basic_string_viewIhSt11char_"
                  "traitsIhEEE") == 0) {
    auto val_ = *std::any_cast<std::shared_ptr<evmone::bytes_view>>(val);
    return std::string("bytes_view_").append(decode_(val_, rev));
  } else
    return "";
}

std::any CreateMultiTypedValueIfNeed(std::any val,
                                     std::shared_ptr<ExecEnv> env) {
  auto type_name = val.type().name();
  if (strcmp(type_name, "St10shared_ptrIN4intx4uintILj256EEEE") == 0)
    return NewUint256Value(std::any_cast<std::shared_ptr<intx::uint256>>(val),
                           env);
  else if (strcmp(type_name, "St10shared_ptrIN4evmc7bytes32EE") == 0)
    return NewHashValue(*std::any_cast<std::shared_ptr<evmc::bytes32>>(val),
                        env);
  else if (strcmp(type_name, "St10shared_ptrIN4evmc7addressEE") == 0)
    return NewAddressValue(*std::any_cast<std::shared_ptr<evmc::address>>(val),
                           env);
  else
    return val;
}

}  // namespace silkworm