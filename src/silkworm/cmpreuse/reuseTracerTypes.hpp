#pragma once
#include <any>
#include <cstdint>
#include <evmc/evmc.hpp>
#include <intx/intx.hpp>
#include <memory>
#include <string>

#include "cmptypes/tracerTypes.hpp"
#include "cmptypes/types.hpp"
#include "reuseTracer.hpp"
#include "reuseTracerOps.hpp"
#include "reuseTracerTypes.hpp"
#include "reuseTracerWorld.hpp"
#include "silkworm/cmpreuse/traceTrie.hpp"
#include "silkworm/state/delta.hpp"
#include "silkworm/types/block.hpp"

namespace silkworm {
// Declaration
struct Log;
struct BlockHeader;
struct Statement;
struct AddrLocation;
class ReuseTracer;
class IntraBlockState;
class TxResID;
class PrecompiledContract;
using TxResIDMap = std::map<evmc::address, std::shared_ptr<TxResID>>;
enum ReuseTracerInfo : int;

struct Variable : public std::enable_shared_from_this<Variable> {
  std::any val;
  std::shared_ptr<Statement> originStatement;
  bool constant;
  bool guardedConstant;
  uint32_t id;
  std::string customNamePart;
  ReuseTracer *tracer;
  std::string cachedName;

  void MarkGuardedConst();
  void MarkConst();
  bool IsConst();
  std::string Name();
  std::shared_ptr<intx::uint256> Uint256();
  bool Bool();
  std::string GetValAsString();
  evmc::address BAddress();
  evmc::bytes32 BHash();
  int Int();
  uint32_t Uint32();
  uint64_t Uint64();
  int64_t Int64();
  evmc::bytes32 ByteArray();
  std::shared_ptr<Variable> LoadBalance(std::shared_ptr<intx::uint256> result);
  std::shared_ptr<Variable> LoadNonce(std::shared_ptr<uint64_t> result);
  std::shared_ptr<Variable> LoadExit(std::shared_ptr<bool> result);
  std::shared_ptr<Variable> LoadEmpty(std::shared_ptr<bool> result);
  std::shared_ptr<Variable> LoadCodeHash();
  std::shared_ptr<Variable> LoadCode(Bytes result);
  std::shared_ptr<Variable> LoadState(std::shared_ptr<Variable> key,
                                      std::shared_ptr<evmc::bytes32> result);
  std::shared_ptr<Variable> LoadCommitedState(
      std::shared_ptr<Variable> key, std::shared_ptr<evmc::bytes32> result);
  std::shared_ptr<Variable> EqualUint256(std::shared_ptr<Variable> rhs);
  //
  std::shared_ptr<Variable> GetBlockHashNumID(
      std::shared_ptr<Variable> addrVar);
  std::shared_ptr<Variable> SetBlockHashNumID(
      std::shared_ptr<Variable> addrVar, std::shared_ptr<Variable> valueID);
  std::shared_ptr<Variable> GetStateValueID(std::shared_ptr<Variable> keyVar);
  std::shared_ptr<Variable> SetStateValueID(std::shared_ptr<Variable> keyVar,
                                            std::shared_ptr<Variable> valueID);
  std::shared_ptr<Variable> SetAddrID(std::shared_ptr<Variable> addrVar,
                                      std::shared_ptr<Variable> valueID);
  std::shared_ptr<Variable> GetAddrID(std::shared_ptr<Variable> addrVar);
  std::shared_ptr<Variable> NGuard(std::string name, std::string guardType);
  std::shared_ptr<Variable> Uint256To32Bytes();
};

enum MVType : int { VTUint256, VTAddress, VTHash };

std::string MVtypeToString(MVType m);

struct MultiTypedValue : Variable {
  MultiTypedValue() : Uint256(nullptr), Addr(nullptr), Hash(nullptr) {}
  std::shared_ptr<intx::uint256> Uint256;
  std::shared_ptr<evmc::address> Addr;
  std::shared_ptr<evmc::bytes32> Hash;
  MVType Typeid{-1};
  std::shared_ptr<intx::uint256> GetUint256();
  evmc::address GetAddress();
  evmc::bytes32 GetHash();
  std::string GetCacheKey();
};

// std::shared_ptr<intx::uint256>
// AddressToUint256(std::shared_ptr<evmc::address> addr);

std::string LimitStringLength(std::string vs, int lenLimit);

struct OpConfig {
  std::string variant;
  std::any param;
};

std::shared_ptr<intx::uint256> _AddressToUint256(
    std::shared_ptr<evmc::address> addr);

std::shared_ptr<intx::uint256> _HashToUint256(
    std::shared_ptr<evmc::bytes32> hash);

std::shared_ptr<evmc::address> _HashToAddress(
    std::shared_ptr<evmc::bytes32> hash);

std::shared_ptr<evmc::bytes32> _AddressToHash(
    std::shared_ptr<evmc::address> addr);

std::shared_ptr<evmc::address> _Uint256ToAddress(
    std::shared_ptr<intx::uint256> v);

std::shared_ptr<evmc::bytes32> _Uint256ToHash(std::shared_ptr<intx::uint256> v);

// typedef evmc::bytes32(GetHashFunc)(uint64_t);
struct ExecEnv {
  ExecEnv(IntraBlockState &state, BlockHeader header)
      : state(state), header(header) {}
  IntraBlockState &state;
  std::vector<std::any> inputs;
  std::shared_ptr<OpConfig> config;
  // hasher
  BlockHeader header;
  // GetHashFunc getHash;
  std::map<evmc::address, PrecompiledContract> precompiles;
  bool isProcess{false};
  std::vector<std::shared_ptr<intx::uint256>> preAllocatedUint256;
  int nextUint256Index{0};
  std::vector<std::shared_ptr<MultiTypedValue>> preAllocatedMultiValues;
  int nextMultiValueIndex{0};
  std::vector<TxResIDMap> preAllocatedResMap;
  int nextResMapIndex{0};
  std::vector<std::map<uint, bool>> preAllocatedAIdToApplied;
  int nextAIdToAppliedIndex{0};
  std::vector<std::shared_ptr<Log>> preAllocatedLogs;
  int nextLogIndex{0};
  std::vector<std::vector<evmc::bytes32>> preAllocatedHashArrays;
  int nextHashArrayIndex{0};
  std::shared_ptr<intx::uint256> GetNewUint256();
  std::shared_ptr<MultiTypedValue> GetNewValue();
  TxResIDMap GetNewResMap();
  std::map<uint, bool> GetNewAIdToApplied();
  std::shared_ptr<Log> GetNewLog();
  std::vector<evmc::bytes32> GetNewHashArray();
  std::shared_ptr<intx::uint256> IntToUint256(int i);
  std::shared_ptr<intx::uint256> CopyUint256(std::shared_ptr<intx::uint256> v);
  std::shared_ptr<evmc::bytes32> Uint256ToHash(
      std::shared_ptr<intx::uint256> v);
};

typedef std::any (*OpExecuteFunc)(std::shared_ptr<ExecEnv>);

struct OpDef : public std::enable_shared_from_this<OpDef> {
  std::string name;
  OpExecuteFunc impFunc;
  OpConfig config;
  bool isStoreOp{false};
  bool isLoadOp{false};
  bool isReadOp{false};
  bool isGuardOp{false};
  uint32_t id{0};
  static std::shared_ptr<OpDef> NewOpDef(std::string nameStr,
                                         OpExecuteFunc impFunc,
                                         std::string configVariant,
                                         bool isStoreOp, bool isLoadOp);
  static std::shared_ptr<OpDef> NewLoadOpDef(OpExecuteFunc impFunc,
                                             std::string configVariant,
                                             std::string funcName);
  static std::shared_ptr<OpDef> NewStoreOpDef(OpExecuteFunc impFunc,
                                              std::string configVariant,
                                              std::string funcName);
  static std::shared_ptr<OpDef> NewReadOpDef(OpExecuteFunc impFunc,
                                             std::string configVariant,
                                             std::string funcName);
  static std::shared_ptr<OpDef> NewSimpleOpDef(OpExecuteFunc impFunc,
                                               std::string funcName);
  static std::shared_ptr<OpDef> NewGuardOpDef(OpExecuteFunc impFunc,
                                              std::string funcName);
  static std::shared_ptr<OpDef> NewGetDataUint256OpDef(OpExecuteFunc impFunc,
                                                       std::string funcName);
  bool IsGuard();
  bool IsLog();
  bool IsVirtual();
  bool IsStates();
  bool IsStateDependencyOp();
  ReuseTracerInfo GetNodeType();
};

struct Statement {
  Statement(std::shared_ptr<OpDef> op, uint64_t opSeq,
            std::shared_ptr<Variable> outVar,
            std::vector<std::shared_ptr<Variable>> inVars)
      : output(outVar), inputs(inVars), op(op), opSeq(opSeq) {
    if (outVar != nullptr)
      outVar->originStatement = std::make_shared<Statement>(*this);
  }
  std::shared_ptr<Variable> output;
  std::vector<std::shared_ptr<Variable>> inputs;
  std::shared_ptr<OpDef> op;
  uint64_t opSeq;
  bool Reverted{false};
  // DebugStatsForStatement* DebugStats;
  bool IsGasOp{false};
};

struct TracerStack {
  std::vector<std::shared_ptr<Variable>> data;
  TracerStack() : data(std::vector<std::shared_ptr<Variable>>(1024)) {}
  int len();
  std::shared_ptr<Variable> Back(int n);
  void ReplaceBack(int n, std::shared_ptr<Variable> v);
  std::vector<std::shared_ptr<Variable>> Data();
  void push(std::shared_ptr<Variable> v);
  void pushN(std::vector<std::shared_ptr<Variable>> vs);
  std::shared_ptr<Variable> pop();
  std::shared_ptr<Variable> top();
  void swap(int n);
  void dup(int n);
  std::shared_ptr<Variable> peek();
};

struct TracerCallFrame {
  TracerCallFrame(ReuseTracer *tracer, std::shared_ptr<Variable> caller,
                  std::shared_ptr<Variable> contract,
                  std::shared_ptr<Variable> codeAddr,
                  std::shared_ptr<Variable> value,
                  std::shared_ptr<Variable> input)
      : callerAddress(caller),
        contractAddress(contract),
        codeAddress(codeAddr),
        value(value),
        input(input),
        code(nullptr),
        codeHash(nullptr),
        retOffset(nullptr),
        retSize(nullptr),
        memory(std::make_shared<evmone::Memory>()),
        stack(std::make_shared<TracerStack>()) {}
  std::shared_ptr<Variable> callerAddress;
  std::shared_ptr<Variable> contractAddress;
  std::shared_ptr<Variable> codeAddress;
  std::shared_ptr<Variable> value;
  std::shared_ptr<Variable> input;

  std::shared_ptr<Variable> code;
  std::shared_ptr<Variable> codeHash;
  std::shared_ptr<Variable> retOffset;
  std::shared_ptr<Variable> retSize;
  std::shared_ptr<evmone::Memory> memory;
  std::shared_ptr<TracerStack> stack;
  Bytes codeCached{};
};

class SpecializationStats {
 public:
  int TotalEVMOpCount{0};
  int PathGuardCount{0};
  int MemDependencyGuardCount{0};
  int StateDependencyGuardCount{0};
  int GasGuardCount{0};
  int EliminatedConstantOpCount{0};
  int EliminatedControlOpCount{0};
  int EliminatedStackOpCount{0};
  int EliminatedMemOpCount{0};
  int EliminatedStateOpCount{0};
  int EliminatedDuplicatedOpCount{0};
  int EliminatedUnusedOpCount{0};
  int ConstraintNodeCount{0};
  int FastPathNodeCount{0};
  int FastPathConstraintCommonNodeCount{0};
  int GeneratedStateDependencyOpCount{0};
  int GeneratedGasOpCount{0};
};

typedef uint (*_FastLoadFieldFunc)(std::shared_ptr<ExecEnv>,
                                   std::shared_ptr<AddrLocation>, std::any);
uint _flfBlockhash(std::shared_ptr<ExecEnv> env,
                   std::shared_ptr<AddrLocation> addrLoc,
                   std::any fastFieldValueToID);
uint _flfCoinbase(std::shared_ptr<ExecEnv> env,
                  std::shared_ptr<AddrLocation> addrLoc,
                  std::any fastFieldValueToID);
uint _flfTimestamp(std::shared_ptr<ExecEnv> env,
                   std::shared_ptr<AddrLocation> addrLoc,
                   std::any fastFieldValueToID);
uint _flfNumber(std::shared_ptr<ExecEnv> env,
                std::shared_ptr<AddrLocation> addrLoc,
                std::any fastFieldValueToID);
uint _flfDifficulty(std::shared_ptr<ExecEnv> env,
                    std::shared_ptr<AddrLocation> addrLoc,
                    std::any fastFieldValueToID);
uint _flfGasLimit(std::shared_ptr<ExecEnv> env,
                  std::shared_ptr<AddrLocation> addrLoc,
                  std::any fastFieldValueToID);
uint _flfBalance(std::shared_ptr<ExecEnv> env,
                 std::shared_ptr<AddrLocation> addrLoc,
                 std::any fastFieldValueToID);
uint _flfNonce(std::shared_ptr<ExecEnv> env,
               std::shared_ptr<AddrLocation> addrLoc,
               std::any fastFieldValueToID);
uint _flfCodeHash(std::shared_ptr<ExecEnv> env,
                  std::shared_ptr<AddrLocation> addrLoc,
                  std::any fastFieldValueToID);
uint _flfExist(std::shared_ptr<ExecEnv> env,
               std::shared_ptr<AddrLocation> addrLoc,
               std::any fastFieldValueToID);
uint _flfEmpty(std::shared_ptr<ExecEnv> env,
               std::shared_ptr<AddrLocation> addrLoc,
               std::any fastFieldValueToID);
uint _flfCode(std::shared_ptr<ExecEnv> env,
              std::shared_ptr<AddrLocation> addrLoc,
              std::any fastFieldValueToID);
uint _flfStorage(std::shared_ptr<ExecEnv> env,
                 std::shared_ptr<AddrLocation> addrLoc,
                 std::any fastFieldValueToID);
uint _flfCommittedStorage(std::shared_ptr<ExecEnv> env,
                          std::shared_ptr<AddrLocation> addrLoc,
                          std::any fastFieldValueToID);
uint _flfCodeSize(std::shared_ptr<ExecEnv> env,
                  std::shared_ptr<AddrLocation> addrLoc,
                  std::any fastFieldValueToID);
extern std::vector<_FastLoadFieldFunc> dispatchFastLoadFieldFuncTable;
}  // namespace silkworm