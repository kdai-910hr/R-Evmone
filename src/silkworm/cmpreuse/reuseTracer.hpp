#pragma once
#include <any>
#include <cstdint>
#include <evmone/tracing.hpp>
#include <intx/intx.hpp>
#include <map>
#include <memory>
#include <silkworm/chain/config.hpp>
#include <silkworm/common/object_pool.hpp>
#include <silkworm/common/util.hpp>
#include <silkworm/execution/analysis_cache.hpp>
#include <silkworm/execution/evm.hpp>
#include <silkworm/state/intra_block_state.hpp>
#include <silkworm/types/block.hpp>
#include <sstream>
#include <vector>

#include "reuseTracerOps.hpp"
#include "reuseTracerTypes.hpp"
#include "reuseTracerWorld.hpp"
#include "traceTrie.hpp"

namespace silkworm {
struct Statement;
struct Variable;
struct TracerCallFrame;
struct TracerWorldState;
struct MemByteCell;
struct BlockHashNumIDM;
struct ExecEnv;
struct OpDef;
struct TracerStack;
struct ReuseTransaction;
class SpecializationStats;
class Cmpreuse;

struct BlockHashNumIDM {
  std::map<uint64_t, uint32_t> mapping;
  bool mutable_;
  BlockHashNumIDM() { mutable_ = false; };
};

class ReuseTracer : public EvmTracer {
 public:
  ReuseTracer(IntraBlockState &statedb, BlockHeader header,
              std::shared_ptr<Cmpreuse> cmpreuse) noexcept
      : cmpreuse(cmpreuse),
        valueCounter(1),
        world(std::make_shared<TracerWorldState>()),
        statedb(statedb),
        header(header),
        IsExternalTransfer(true),
        blockHashNumIDs(std::make_shared<BlockHashNumIDM>()),
        execEnv(std::make_shared<ExecEnv>(statedb, header)),
        specializationStats(std::make_shared<SpecializationStats>()) {
    cmpreuse = std::make_shared<Cmpreuse>();
    snapshotStartingPoints.emplace_back(0);
    Uint256_0 = ConstVarWithName(std::make_shared<intx::uint256>(0), "ui0");
    Uint256_1 = ConstVarWithName(std::make_shared<intx::uint256>(1), "ui1");
    Uint256_32 = ConstVarWithName(std::make_shared<intx::uint256>(32), "ui32");
    Uint256_64 = ConstVarWithName(std::make_shared<intx::uint256>(0), "ui64");
    Uint256_96 = ConstVarWithName(std::make_shared<intx::uint256>(0), "ui96");
    Bool_false = ConstVarWithName(std::make_shared<bool>(false), "false");
    Bool_true = ConstVarWithName(std::make_shared<bool>(true), "true");
    ByteArray_Empty = ConstVarWithName(std::make_shared<Bytes>(), "[0]byte");
    returnData = ByteArray_Empty;
    tx = std::make_shared<ReuseTransaction>();
  }
  // ReuseTracer() noexcept {}

  virtual ~ReuseTracer() noexcept override {}

  void on_execution_start(evmc_revision rev, const evmc_message &msg,
                          evmone::bytes_view code) noexcept override;
  void on_instruction_start(
      uint32_t pc, const intx::uint256 *stack_top, int stack_height,
      const evmone::ExecutionState &state,
      const IntraBlockState &intra_block_state) noexcept override;

  void on_execution_end(
      const evmc_result &result,
      const IntraBlockState &intra_block_state) noexcept override;
  void on_precompiled_run(
      const evmc_result &result, int64_t gas,
      const IntraBlockState &intra_block_state) noexcept override;
  void on_reward_granted(
      const CallResult & /*result*/,
      const IntraBlockState & /*intra_block_state*/) noexcept override;

  bool execution_start_called() const;
  bool execution_end_called() const;
  const Bytes &bytecode() const;
  const evmc_revision &rev() const;
  const evmc_message &msg() const;
  const std::vector<uint32_t> &pc_stack() const;
  const std::map<uint32_t, std::size_t> &memory_size_stack() const;
  const std::map<uint32_t, evmc::bytes32> &storage_stack() const;
  const CallResult &result() const;
  //
  std::shared_ptr<TracerCallFrame> PeekCallFrame();
  std::shared_ptr<TracerCallFrame> CF();
  std::shared_ptr<TracerStack> Stack();
  std::shared_ptr<evmone::Memory> Mem_();
  std::shared_ptr<Variable> Pop();
  void Push(std::shared_ptr<Variable>);
  void PushCallFrame(std::shared_ptr<TracerCallFrame> cf);
  std::shared_ptr<TracerCallFrame> PopCallFrame();
  int GetStackSize();
  std::shared_ptr<intx::uint256> GetTopStack();
  void StartNewCall(std::shared_ptr<Variable> caller,
                    std::shared_ptr<Variable> contract,
                    std::shared_ptr<Variable> codeAddr,
                    std::shared_ptr<Variable> value,
                    std::shared_ptr<Variable> input);
  void MarkUnimplementedOp();
  void MarkNotExternalTransfer();
  void MarkCompletedTrace(bool failed);
  std::shared_ptr<Variable> VarWithName(std::any val, std::string name);
  std::shared_ptr<Variable> ConstVarWithName(std::any val, std::string name);
  std::shared_ptr<Statement> NewStatement(
      std::shared_ptr<OpDef> f, std::shared_ptr<Variable> outputVar,
      std::vector<std::shared_ptr<Variable>> inputVars);
  std::shared_ptr<Statement> AppendNewStatement(
      std::shared_ptr<OpDef> f, std::shared_ptr<Variable> outputVar,
      std::vector<std::shared_ptr<Variable>> inputVars);
  std::shared_ptr<Variable> Trace(
      std::shared_ptr<OpDef> f, bool output_is_null, std::any output,
      std::vector<std::shared_ptr<Variable>> inputVars);
  std::shared_ptr<Variable> TraceWithName(
      std::shared_ptr<OpDef> f, bool output_is_null, std::any output,
      std::string outputVarNamePart,
      std::vector<std::shared_ptr<Variable>> inputVars);
  void guardBlockHashNum(std::shared_ptr<Variable> numVar);
  std::shared_ptr<Variable> GetCachedHeaderRead(
      std::string variant, std::vector<std::shared_ptr<Variable>> vars);
  void SetCachedHeadRead(std::string variant,
                         std::shared_ptr<Variable> outputVar,
                         std::vector<std::shared_ptr<Variable>> vars);
  void CallTraceMethod(evmc_opcode opcode, const evmone::ExecutionState &state);
  std::shared_ptr<Variable> traceOneOperandsOp(std::shared_ptr<OpDef> op);
  std::shared_ptr<Variable> traceTwoOperandsOp(std::shared_ptr<OpDef> op);
  std::shared_ptr<Variable> traceThreeOperandsOp(std::shared_ptr<OpDef> op);
  // silkworm::Bytes code_;
  //   private:
  bool execution_start_called_{false};
  bool execution_end_called_{false};
  std::optional<evmc::address> contract_address_;
  std::optional<evmc::bytes32> key_;
  evmc_revision rev_;
  evmc_message msg_;
  Bytes bytecode_;
  std::vector<uint32_t> pc_stack_;
  std::map<uint32_t, std::size_t> memory_size_stack_;
  std::map<uint32_t, evmc::bytes32> storage_stack_;
  CallResult result_;
  // std::stack<intx::uint256> stack_;

  std::shared_ptr<Cmpreuse> cmpreuse;
  std::shared_ptr<Receipt> receipt;
  uint64_t roundID;
  evmc::bytes32 txHash;
  std::shared_ptr<ReuseTransaction> tx;
  std::vector<std::shared_ptr<Statement>> Statements;
  std::map<std::string, std::shared_ptr<Variable>> cachedConstants;
  uint32_t valueCounter;
  std::vector<std::shared_ptr<TracerCallFrame>> callFrameStack;
  std::shared_ptr<Variable> returnData;
  std::vector<uint> snapshotStartingPoints;
  std::shared_ptr<TracerWorldState> world;
  IntraBlockState &statedb;
  BlockHeader header;
  std::map<std::string, std::shared_ptr<Variable>> cachedHeaderRead;
  std::map<std::string, std::shared_ptr<Variable>> cachedComputes;
  // std::map<std::shared_ptr<Variable>, bool> isComparedOpOutput;
  //   std::map<std::shared_ptr<Variable>, std::shared_ptr<Variable>>
  //       isZeroCachedResult;
  //   std::map<std::shared_ptr<Variable>, std::shared_ptr<Variable>>
  //       byteArrayCachedSize;
  //   std::map<std::shared_ptr<Variable>,
  //   std::vector<std::shared_ptr<MemByteCell>>>
  //       byteArrayOriginCells;
  std::map<std::shared_ptr<Variable>, std::shared_ptr<Variable>>
      byte32VarToUint256Var;
  std::map<std::shared_ptr<Variable>, std::shared_ptr<Variable>>
      Uint256VarToByte32Var;
  uint64_t currentPC;
  bool EncounterUnimplementedCode{false};
  bool IsExternalTransfer{false};
  bool IscompleteTrace{false};
  std::shared_ptr<Variable> Uint256_0;
  std::shared_ptr<Variable> Uint256_1;
  std::shared_ptr<Variable> Uint256_32;
  std::shared_ptr<Variable> Uint256_96;
  std::shared_ptr<Variable> Uint256_64;
  std::shared_ptr<Variable> Bool_false;
  std::shared_ptr<Variable> Bool_true;
  std::shared_ptr<Variable> ByteArray_Empty;
  std::shared_ptr<Variable> txFrom;
  std::shared_ptr<Variable> txTo;
  std::shared_ptr<Variable> txGasPrice_Uint256;
  std::shared_ptr<Variable> txGas_uint64;
  std::shared_ptr<Variable> txValue;
  std::shared_ptr<Variable> txData_byteArray;
  std::shared_ptr<Variable> txNonce_uint64;
  uint64_t currentGas;
  int OpCount;
  bool DebugFlag;
  std::map<std::shared_ptr<Variable>, bool> guardedBlockHashNum;
  std::shared_ptr<BlockHashNumIDM> blockHashNumIDs;
  std::shared_ptr<Variable> blockHashNumIDMVar;
  bool hasNonConstBlockHashNum;
  std::shared_ptr<ExecEnv> execEnv;
  std::shared_ptr<SpecializationStats> specializationStats;
  bool isGeneratingGasOp;
};

extern uint8_t *input_data_;

std::shared_ptr<MultiTypedValue> NewUint256Value(
    std::shared_ptr<intx::uint256> v, std::shared_ptr<ExecEnv> env);
std::shared_ptr<MultiTypedValue> NewAddressValue(evmc::address addr,
                                                 std::shared_ptr<ExecEnv> env);
std::shared_ptr<MultiTypedValue> NewHashValue(evmc::bytes32 hash,
                                              std::shared_ptr<ExecEnv> env);
std::any CreateMultiTypedValueIfNeed(std::any val,
                                     std::shared_ptr<ExecEnv> env);
}  // namespace silkworm