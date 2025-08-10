#include "reuseTracerTypes.hpp"

#include <cstdint>

#include "evmc/evmc.hpp"
#include "silkworm/cmpreuse/cmptypes/types.hpp"
#include "silkworm/cmpreuse/reuseTracerOps.hpp"
#include "silkworm/cmpreuse/reuseTracerWorld.hpp"

namespace silkworm {
void Variable::MarkGuardedConst() {
  guardedConstant = true;
  cachedName = "";
}
void Variable::MarkConst() { constant = true; }
bool Variable::IsConst() { return constant || guardedConstant; }
std::string Variable::Name() {
  if (cachedName != "") return cachedName;
  std::string prefix = "";
  if (constant)
    prefix += "c";
  else if (guardedConstant)
    prefix += "g";
  else
    prefix += "v";
  std::string name = prefix + std::to_string(id);
  if (customNamePart != "") name.append("_" + customNamePart);
  cachedName = name;
  return name;
}
std::shared_ptr<intx::uint256> Variable::Uint256() {
  return (std::any_cast<std::shared_ptr<MultiTypedValue>>(val))->GetUint256();
}
bool Variable::Bool() { return *std::any_cast<std::shared_ptr<bool>>(val); }
std::string Variable::GetValAsString() {
  return *std::any_cast<std::shared_ptr<std::string>>(val);
}
evmc::address Variable::BAddress() {
  return (std::any_cast<std::shared_ptr<MultiTypedValue>>(val))->GetAddress();
}
evmc::bytes32 Variable::BHash() {
  return (std::any_cast<std::shared_ptr<MultiTypedValue>>(val))->GetHash();
}
int Variable::Int() { return *std::any_cast<std::shared_ptr<int>>(val); }
uint32_t Variable::Uint32() {
  return *std::any_cast<std::shared_ptr<uint32_t>>(val);
}
uint64_t Variable::Uint64() {
  return *std::any_cast<std::shared_ptr<uint64_t>>(val);
}
int64_t Variable::Int64() {
  return *std::any_cast<std::shared_ptr<int64_t>>(val);
}

std::shared_ptr<Variable> Variable::NGuard(std::string name,
                                           std::string guardType) {
  auto v = shared_from_this();
  if (IsConst()) return v;
  auto annotation =
      tracer->ConstVarWithName(std::make_shared<std::string>(name), name);
  auto gType = tracer->ConstVarWithName(
      std::make_shared<std::string>(guardType), guardType);
  auto out = tracer->Trace(OP_Guard, true, nullptr, {v, annotation, gType});
  return out;
}
std::shared_ptr<Variable> Variable::GetBlockHashNumID(
    std::shared_ptr<Variable> addrVar) {
  return tracer->TraceWithName(OP_GetBlockHashNumID, true, nullptr, "nID",
                               {shared_from_this(), addrVar});
}
std::shared_ptr<Variable> Variable::SetBlockHashNumID(
    std::shared_ptr<Variable> addrVar, std::shared_ptr<Variable> valueID) {
  return tracer->TraceWithName(OP_SetBlockHashNumID, true, nullptr, "nIDM",
                               {shared_from_this(), addrVar, valueID});
}
std::shared_ptr<Variable> Variable::GetStateValueID(
    std::shared_ptr<Variable> keyVar) {
  return tracer->TraceWithName(OP_GetStateValueID, true, nullptr, "sID",
                               {shared_from_this(), keyVar});
}
std::shared_ptr<Variable> Variable::SetStateValueID(
    std::shared_ptr<Variable> keyVar, std::shared_ptr<Variable> valueID) {
  return tracer->TraceWithName(OP_SetStateValueID, true, nullptr, "sIDM",
                               {shared_from_this(), keyVar, valueID});
}
std::shared_ptr<Variable> Variable::GetAddrID(
    std::shared_ptr<Variable> addrVar) {
  return tracer->TraceWithName(OP_GetAddrID, true, nullptr, "aID",
                               {shared_from_this(), addrVar});
}
std::shared_ptr<Variable> Variable::SetAddrID(
    std::shared_ptr<Variable> addrVar, std::shared_ptr<Variable> valueID) {
  return tracer->TraceWithName(OP_SetAddrID, true, nullptr, "aIDM",
                               {shared_from_this(), addrVar, valueID});
}
std::shared_ptr<Variable> Variable::Uint256To32Bytes() {
  auto v = shared_from_this();
  auto t = tracer;
  auto it = t->Uint256VarToByte32Var.find(v);
  if (it != t->Uint256VarToByte32Var.end()) return it->second;
  auto byte32Var = tracer->TraceWithName(OP_Uint256To32Bytes, true, nullptr,
                                         "_32Bytes", {v});
  t->byte32VarToUint256Var[byte32Var] = v;
  return byte32Var;
}
std::shared_ptr<Variable> Variable::LoadBalance(
    std::shared_ptr<intx::uint256> result) {
  if (result == nullptr) {
    return tracer->TraceWithName(OP_LoadBalance, true, nullptr, "Balance",
                                 {shared_from_this()});
  }
  return tracer->TraceWithName(OP_LoadBalance, false, result, "Balance",
                               {shared_from_this()});
}
std::shared_ptr<Variable> Variable::LoadState(
    std::shared_ptr<Variable> key, std::shared_ptr<evmc::bytes32> result) {
  if (!result) {
    return tracer->TraceWithName(OP_LoadState, true, nullptr, "state",
                                 {shared_from_this(), key});
  } else
    return tracer->TraceWithName(OP_LoadState, false, result, "state",
                                 {shared_from_this(), key});
}
std::shared_ptr<Variable> Variable::LoadCommitedState(
    std::shared_ptr<Variable> key, std::shared_ptr<evmc::bytes32> result) {
  if (!result)
    return tracer->Trace(OP_LoadCommittedState, true, nullptr,
                         {shared_from_this(), key});
  else
    return tracer->Trace(OP_LoadCommittedState, false, result,
                         {shared_from_this(), key});
}
std::shared_ptr<Variable> Variable::EqualUint256(
    std::shared_ptr<Variable> rhs) {
  if (shared_from_this() == rhs) return tracer->Bool_true;
  return tracer->Trace(OP_EqualUint256, true, nullptr,
                       {shared_from_this(), rhs});
}
//
std::string LimitStringLength(std::string vs, int lenLimit) {
  std::string res = "";
  res.append(vs);
  if ((int)vs.size() > lenLimit) {
    int l = lenLimit / 2;
    int r = lenLimit - l;
    res = vs.substr(0, l) + " ... " + vs.substr(vs.size() - r - 1);
  }
  return res;
}

std::string MVtypeToString(MVType m) {
  switch (m) {
    case MVType::VTUint256:
      return "Uint256";
    case MVType::VTAddress:
      return "Address";
    case MVType::VTHash:
      return "Hash";
    default:
      std::cout << "Error: Unknown type." << std::endl;
      exit(-1);
  }
  return "";
}

std::shared_ptr<intx::uint256> _AddressToUint256(
    std::shared_ptr<evmc::address> addr) {
  uint64_t tmp = 0;
  for (int i = 0; i < 8; i++)
    tmp = (tmp << 8) + static_cast<uint64_t>((*addr).bytes[12 + i]);
  return std::make_shared<intx::uint256>(tmp);
}

std::shared_ptr<intx::uint256> _HashToUint256(
    std::shared_ptr<evmc::bytes32> hash) {
  uint64_t tmp = 0;
  for (int i = 0; i < 8; i++)
    tmp = (tmp << 8) + static_cast<uint64_t>((*hash).bytes[24 + i]);
  return std::make_shared<intx::uint256>(tmp);
}

std::shared_ptr<evmc::address> _HashToAddress(
    std::shared_ptr<evmc::bytes32> hash) {
  uint64_t v_ = 0;
  for (int i = 0; i < 8; i++)
    v_ = (v_ << 8) + static_cast<uint64_t>((*hash).bytes[24 + i]);
  return std::make_shared<evmc::address>(v_);
}

std::shared_ptr<evmc::bytes32> _AddressToHash(
    std::shared_ptr<evmc::address> addr) {
  uint64_t v_ = 0;
  for (int i = 0; i < 8; i++)
    v_ = (v_ << 8) + static_cast<uint64_t>((*addr).bytes[12 + i]);
  return std::make_shared<evmc::bytes32>(v_);
}

std::shared_ptr<evmc::address> _Uint256ToAddress(
    std::shared_ptr<intx::uint256> v) {
  return std::make_shared<evmc::address>(intx::be::trunc<evmc::address>(*v));
}

std::shared_ptr<evmc::bytes32> _Uint256ToHash(
    std::shared_ptr<intx::uint256> v) {
  return std::make_shared<evmc::bytes32>(intx::be::store<evmc::bytes32>(*v));
}

// MultiTypedValue
std::string MultiTypedValue::GetCacheKey() {
  switch (Typeid) {
    case VTUint256:
      return std::string("Uint256_") + to_string(*Uint256);
    case VTAddress:
      return std::string("Address_") + to_hex(ByteView(*Addr), true);
    case VTHash:
      return std::string("Hash_") + to_hex(ByteView(*Hash), true);
    default:
      std::cout << "Error: No such Typeid " << Typeid << std::endl;
      exit(-1);
  }
  return "";
}
std::shared_ptr<intx::uint256> MultiTypedValue::GetUint256() {
  switch (Typeid) {
    case VTUint256:
      if (Uint256 == nullptr) {
        std::cout << "Error: Nil uint256." << std::endl;
        exit(-1);
      }
      break;
    case VTAddress:
      if (Uint256 == nullptr) Uint256 = _AddressToUint256(Addr);
      break;
    case VTHash:
      if (Uint256 == nullptr) Uint256 = _HashToUint256(Hash);
      break;
    default:
      std::cout << "Error: Get Uint256 from " + MVtypeToString(Typeid) + "."
                << std::endl;
      exit(-1);
  }
  return Uint256;
}

evmc::address MultiTypedValue::GetAddress() {
  switch (Typeid) {
    case VTAddress:
      if (Addr == nullptr) {
        std::cout << "Error: Nil addr." << std::endl;
        exit(-1);
      }
      break;
    case VTUint256:
      if (Addr == nullptr) Addr = _Uint256ToAddress(Uint256);
      break;
    case VTHash:
      if (Addr == nullptr) Addr = _HashToAddress(Hash);
      break;
    default:
      std::cout << "Error: Get Address from " + MVtypeToString(Typeid) + "."
                << std::endl;
      exit(-1);
  }
  return *Addr;
}

evmc::bytes32 MultiTypedValue::GetHash() {
  switch (Typeid) {
    case VTUint256:
      if (Hash == nullptr) Hash = _Uint256ToHash(Uint256);
      break;
    case VTHash:
      if (Hash == nullptr) {
        std::cout << "Error: Nil hash." << std::endl;
        exit(-1);
      }
      break;
    case VTAddress:
      if (Hash == nullptr) Hash = _AddressToHash(Addr);
      break;
    default:
      std::cout << "Error: Get Hash from " + MVtypeToString(Typeid) + "."
                << std::endl;
      exit(-1);
  }
  return *Hash;
}

// OpDef
uint32_t OPCounter = 0;
std::shared_ptr<OpDef> OpDef::NewOpDef(std::string nameStr,
                                       OpExecuteFunc impFunc,
                                       std::string configVariant,
                                       bool isStoreOp, bool isLoadOp) {
  OpConfig config;
  config.variant = configVariant;
  auto tmp = std::make_shared<OpDef>();
  tmp->name = nameStr;
  tmp->impFunc = impFunc;
  tmp->config = config;
  tmp->isStoreOp = isStoreOp;
  tmp->isLoadOp = isLoadOp;
  tmp->isGuardOp = false;
  tmp->isReadOp = false;
  tmp->id = OPCounter++;
  return tmp;
}
std::shared_ptr<OpDef> OpDef::NewLoadOpDef(OpExecuteFunc impFunc,
                                           std::string configVariant,
                                           std::string funcName) {
  return NewOpDef(funcName + configVariant, impFunc, configVariant, false,
                  true);
}
std::shared_ptr<OpDef> OpDef::NewStoreOpDef(OpExecuteFunc impFunc,
                                            std::string configVariant,
                                            std::string funcName) {
  return NewOpDef(funcName + configVariant, impFunc, configVariant, true,
                  false);
}
std::shared_ptr<OpDef> OpDef::NewReadOpDef(OpExecuteFunc impFunc,
                                           std::string configVariant,
                                           std::string funcName) {
  auto op =
      NewOpDef(funcName + configVariant, impFunc, configVariant, false, false);
  op->isReadOp = true;
  return op;
}
std::shared_ptr<OpDef> OpDef::NewSimpleOpDef(OpExecuteFunc impFunc,
                                             std::string funcName) {
  return NewOpDef(funcName, impFunc, "", false, false);
}
std::shared_ptr<OpDef> OpDef::NewGetDataUint256OpDef(OpExecuteFunc impFunc,
                                                     std::string funcName) {
  auto op = NewOpDef(funcName, impFunc, "GetDataUint256", false, false);
  op->isReadOp = true;
  return op;
}
uint32_t guardID = 0;
std::shared_ptr<OpDef> OpDef::NewGuardOpDef(OpExecuteFunc impFunc,
                                            std::string funcName) {
  auto op = NewOpDef(funcName, impFunc, "", false, false);
  op->isGuardOp = true;
  if (guardID == 0)
    guardID = op->id;
  else
    op->id = guardID;
  return op;
}
bool OpDef::IsGuard() { return isGuardOp; }
ReuseTracerInfo OpDef::GetNodeType() {
  auto variant = config.variant;
  if (isReadOp) {
    if (variant == "Coinbase") return Coinbase;
    if (variant == "Timestamp") return Timestamp;
    if (variant == "Number") return Number;
    if (variant == "Difficulty") return Difficulty;
    if (variant == "GasLimit") return GasLimit;
    if (variant == "BlockHash") return Blockhash;
    std::cout << "Error: Unknown fRead variant." << std::endl;
    exit(-1);
  } else if (isLoadOp) {
    if (variant == "Nonce") return Nonce;
    if (variant == "Balance") return Balance;
    if (variant == "Exist") return Exist;
    if (variant == "Empty") return Empty;
    if (variant == "CodeHash") return CodeHash;
    if (variant == "CodeSize") return CodeSize;
    if (variant == "Code") return Code;
    if (variant == "Storage") return Storage;
    if (variant == "CommittedStorage") return CommittedStorage;
    std::cout << "Error: Unknown fLoad variant " << variant << std::endl;
    exit(-1);
  }
  assert(false);
  return ReuseTracerInfo{0};
}
// bool OpDef::IsStateDependencyOp()
bool OpDef::IsLog() { return std::make_shared<OpDef>(*this) == OP_StoreLog; }
bool OpDef::IsVirtual() {
  auto variant = config.variant;
  return variant == "GasUsed" || variant == "Failed";
}
bool OpDef::IsStates() {
  auto variant = config.variant;
  return variant == "GasUsed" || variant == "Failed";
}
bool OpDef::IsStateDependencyOp() {
  auto op = shared_from_this();
  return op == OP_GetAddrID || op == OP_GetBlockHashNumID ||
         op == OP_GetStateValueID || op == OP_SetAddrID ||
         op == OP_SetBlockHashNumID || op == OP_SetStateValueID;
}
// ExecEnv
std::shared_ptr<intx::uint256> ExecEnv::GetNewUint256() {
  if (!isProcess || nextUint256Index >= (int)preAllocatedUint256.size()) {
    return std::make_shared<intx::uint256>();
  }
  auto ret = preAllocatedUint256[nextUint256Index];
  nextUint256Index++;
  return ret;
}
std::shared_ptr<MultiTypedValue> ExecEnv::GetNewValue() {
  if (!isProcess ||
      nextMultiValueIndex >= (int)preAllocatedMultiValues.size()) {
    return std::make_shared<MultiTypedValue>();
  }
  auto ret = preAllocatedMultiValues[nextMultiValueIndex++];
  return ret;
}
TxResIDMap ExecEnv::GetNewResMap() {
  if (!isProcess || nextResMapIndex >= (int)preAllocatedResMap.size()) {
    return TxResIDMap();
  }
  auto ret = preAllocatedResMap[nextResMapIndex++];
  return ret;
}
std::map<uint, bool> ExecEnv::GetNewAIdToApplied() {
  if (!isProcess ||
      nextAIdToAppliedIndex >= (int)preAllocatedAIdToApplied.size()) {
    return std::map<uint, bool>();
  }
  auto ret = preAllocatedAIdToApplied[nextAIdToAppliedIndex++];
  return ret;
}
std::shared_ptr<Log> ExecEnv::GetNewLog() {
  if (!isProcess || nextLogIndex >= (int)preAllocatedLogs.size()) {
    return std::make_shared<Log>();
  }
  auto ret = preAllocatedLogs[nextLogIndex++];
  return ret;
}
std::vector<evmc::bytes32> ExecEnv::GetNewHashArray() {
  if (!isProcess || nextHashArrayIndex >= (int)preAllocatedHashArrays.size()) {
    return std::vector<evmc::bytes32>();
  }
  auto ret = preAllocatedHashArrays[nextHashArrayIndex++];
  return ret;
}
std::shared_ptr<intx::uint256> ExecEnv::IntToUint256(int i) {
  return std::make_shared<intx::uint256>(i);
}
std::shared_ptr<intx::uint256> ExecEnv::CopyUint256(
    std::shared_ptr<intx::uint256> v) {
  return std::make_shared<intx::uint256>((*v)[0], (*v)[1], (*v)[2], (*v)[3]);
}
std::shared_ptr<evmc::bytes32> ExecEnv::Uint256ToHash(
    std::shared_ptr<intx::uint256> v) {
  return _Uint256ToHash(v);
}
// TracerStack
int TracerStack::len() { return data.size(); }
std::shared_ptr<Variable> TracerStack::Back(int n) {
  return data[len() - n - 1];
}
void TracerStack::ReplaceBack(int n, std::shared_ptr<Variable> v) {
  data[len() - n - 1] = v;
}
std::vector<std::shared_ptr<Variable>> TracerStack::Data() { return data; }
void TracerStack::push(std::shared_ptr<Variable> v) { data.emplace_back(v); }
void TracerStack::pushN(std::vector<std::shared_ptr<Variable>> vs) {
  data.insert(data.end(), vs.begin(), vs.end());
}
std::shared_ptr<Variable> TracerStack::pop() {
  auto ret = data[len() - 1];
  data.pop_back();
  return ret;
}
std::shared_ptr<Variable> TracerStack::top() {
  auto ret = data[len() - 1];
  return ret;
}
void TracerStack::swap(int n) {
  std::swap(data[len() - n - 1], data[len() - 1]);
}
void TracerStack::dup(int n) { data.emplace_back(data[len() - n]); }
std::shared_ptr<Variable> TracerStack::peek() { return data[len() - 1]; }

// _FastLoadFieldFunc
uint _flfBlockhash(std::shared_ptr<ExecEnv> env,
                   std::shared_ptr<AddrLocation> addrLoc,
                   std::any fastFieldValueToID) {
  assert(addrLoc->field == BlockHash);
  auto value = evmc::bytes32{};
  return std::any_cast<std::map<evmc::bytes32, uint>>(
      fastFieldValueToID)[value];
}
uint _flfCoinbase(std::shared_ptr<ExecEnv> env,
                  std::shared_ptr<AddrLocation> addrLoc,
                  std::any fastFieldValueToID) {
  assert(addrLoc->field == Coinbase);
  auto value = env->header.beneficiary;
  return std::any_cast<std::map<evmc::address, uint>>(
      fastFieldValueToID)[value];
}
uint _flfTimestamp(std::shared_ptr<ExecEnv> env,
                   std::shared_ptr<AddrLocation> addrLoc,
                   std::any fastFieldValueToID) {
  assert(addr->field == Timestamp);
  auto value = env->header.timestamp;
  return std::any_cast<std::map<uint64_t, uint>>(fastFieldValueToID)[value];
}
uint _flfNumber(std::shared_ptr<ExecEnv> env,
                std::shared_ptr<AddrLocation> addrLoc,
                std::any fastFieldValueToID) {
  assert(addrLoc->field == Number);
  auto value = env->header.number;
  return std::any_cast<std::map<uint64_t, uint>>(fastFieldValueToID)[value];
}
uint _flfDifficulty(std::shared_ptr<ExecEnv> env,
                    std::shared_ptr<AddrLocation> addrLoc,
                    std::any fastFieldValueToID) {
  assert(addrLoc->field == Difficulty);
  auto value = env->header.difficulty;
  return std::any_cast<std::map<uint64_t, uint>>(fastFieldValueToID)[value[0]];
}
uint _flfGasLimit(std::shared_ptr<ExecEnv> env,
                  std::shared_ptr<AddrLocation> addrLoc,
                  std::any fastFieldValueToID) {
  assert(addrLoc->field == GasLimit);
  auto value = env->header.gas_limit;
  return std::any_cast<std::map<uint64_t, uint>>(fastFieldValueToID)[value];
}
uint _flfBalance(std::shared_ptr<ExecEnv> env,
                 std::shared_ptr<AddrLocation> addrLoc,
                 std::any fastFieldValueToID) {
  assert(addrLoc->field == Balance);
  auto value = env->state.get_balance(addrLoc->address);
  auto k = _Uint256ToHash(std::make_shared<intx::uint256>(value));
  return std::any_cast<std::map<evmc::bytes32, uint>>(fastFieldValueToID)[*k];
}
uint _flfNonce(std::shared_ptr<ExecEnv> env,
               std::shared_ptr<AddrLocation> addrLoc,
               std::any fastFieldValueToID) {
  assert(addrLoc->field == Nonce);
  auto value = env->state.get_nonce(addrLoc->address);
  return std::any_cast<std::map<uint64_t, uint>>(fastFieldValueToID)[value];
}
uint _flfCodeHash(std::shared_ptr<ExecEnv> env,
                  std::shared_ptr<AddrLocation> addrLoc,
                  std::any fastFieldValueToID) {
  assert(addrLoc->field == CodeHash);
  auto value = env->state.get_code_hash(addrLoc->address);
  return std::any_cast<std::map<evmc::bytes32, uint>>(
      fastFieldValueToID)[value];
}
uint _flfExist(std::shared_ptr<ExecEnv> env,
               std::shared_ptr<AddrLocation> addrLoc,
               std::any fastFieldValueToID) {
  assert(addrLoc->field == Exist);
  auto value = env->state.exists(addrLoc->address);
  return std::any_cast<std::map<bool, uint>>(fastFieldValueToID)[value];
}
uint _flfEmpty(std::shared_ptr<ExecEnv> env,
               std::shared_ptr<AddrLocation> addrLoc,
               std::any fastFieldValueToID) {
  assert(addrLoc->field == Empty);
  auto value = env->state.is_dead(addrLoc->address);
  return std::any_cast<std::map<bool, uint>>(fastFieldValueToID)[value];
}
uint _flfCode(std::shared_ptr<ExecEnv> env,
              std::shared_ptr<AddrLocation> addrLoc,
              std::any fastFieldValueToID) {
  assert(addrLoc->field == Code);
  auto value = to_hex(env->state.get_code(addrLoc->address));
  return std::any_cast<std::map<std::string, uint>>(fastFieldValueToID)[value];
}
uint _flfStorage(std::shared_ptr<ExecEnv> env,
                 std::shared_ptr<AddrLocation> addrLoc,
                 std::any fastFieldValueToID) {
  assert(addrLoc->field == Storage);
  auto value = env->state.get_current_storage(
      addrLoc->address, std::any_cast<evmc::bytes32>(addrLoc->loc));
  return std::any_cast<std::map<evmc::bytes32, uint>>(
      fastFieldValueToID)[value];
}
uint _flfCommittedStorage(std::shared_ptr<ExecEnv> env,
                          std::shared_ptr<AddrLocation> addrLoc,
                          std::any fastFieldValueToID) {
  assert(addrLoc->field == CommittedStorage);
  auto value = env->state.get_original_storage(
      addrLoc->address, std::any_cast<evmc::bytes32>(addrLoc->loc));
  return std::any_cast<std::map<evmc::bytes32, uint>>(
      fastFieldValueToID)[value];
}
uint _flfCodeSize(std::shared_ptr<ExecEnv> env,
                  std::shared_ptr<AddrLocation> addrLoc,
                  std::any fastFieldValueToID) {
  // ZYFTODO
  return 0;
}

std::vector<_FastLoadFieldFunc> dispatchFastLoadFieldFuncTable = {
    nullptr,       _flfBlockhash, _flfCoinbase,
    _flfTimestamp, _flfNumber,    _flfDifficulty,
    _flfGasLimit,  _flfBalance,   _flfNonce,
    _flfCodeHash,  _flfExist,     _flfEmpty,
    _flfCode,      _flfStorage,   _flfCommittedStorage,
    nullptr,       nullptr,       nullptr,
    nullptr,       _flfCodeSize};
}  // namespace silkworm