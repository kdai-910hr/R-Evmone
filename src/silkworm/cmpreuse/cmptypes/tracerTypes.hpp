#pragma once
#include <evmc/evmc.h>

#include <cstdint>
#include <memory>
#include <mutex>
#include <silkworm/common/lru_cache.hpp>
#include <string>
#include <vector>

#include "evmc/evmc.hpp"
#include "evmone/execution_state.hpp"
#include "silkworm/cmpreuse/cmptypes/types.hpp"
#include "silkworm/cmpreuse/reuseTracerTypes.hpp"
#include "silkworm/cmpreuse/traceTrie.hpp"
#include "silkworm/state/delta.hpp"
#include "silkworm/state/intra_block_state.hpp"
#include "silkworm/types/block.hpp"
#include "silkworm/types/receipt.hpp"
#include "silkworm/types/transaction.hpp"

namespace silkworm {
struct RWMutex;
struct MixStatus;
struct PreplayResult;
struct WObjectWeakReference;
struct WriteState;
struct AddrLocValue;
class TraceTrieSearchResult;
class STrace;
class TxPreplay;
class ReuseStatus;
class PreplayResTrie;
class PreplayResTrieNode;
class RWRecord;
enum AbortStorage : int;
using Bytes = std::basic_string<uint8_t>;
class PrecompiledContract {
 public:
  virtual uint64_t RequiredGas(Bytes &byte);
  virtual void Run(Bytes &byte, std::string &err);
};

class IReuseTracer {
 public:
  virtual uint Snapshot();
  virtual void RevertToSnapshot(uint snapShotID);
  virtual void InitTx(const evmc::address &from, const evmc::address &to,
                      evmc::bytes32 gasPrice, evmc::bytes32 value, uint64_t gas,
                      uint64_t nonce, const silkworm::Bytes &data);
  virtual void TracePreCheck();
  virtual void TraceIncCallerNonce();
  virtual void TraceCanTransfer();
  virtual void TraceAssertCodeAddrExistence();
  virtual void TraceGuardIsCodeAddressPrecompiled();
  virtual void TraceAssertValueZeroness();
  virtual void TraceTransfer();
  virtual void TraceGuardCodeLen();
  virtual void TraceRefund(evmc::bytes32, uint64_t);
  virtual void TraceAssertStackValueZeroness();
  virtual void TraceAssertStackValueSelf(std::vector<int> &);
  virtual void TraceGasSStore();
  virtual void TraceGasSStoreEIP2200();
  virtual void TraceAssertExpByteLen();
  virtual void TraceGasCall();
  virtual void TraceGasCallCode();
  virtual void TraceGasDelegateOrStaticCall();
  virtual void TraceGasSelfdestruct();
  virtual void TraceOpByName(std::string, uint64_t, uint64_t);
  virtual void TraceCallReturn(std::string err, std::string reverted,
                               bool nilOrEmptyReturnData);
  virtual void TraceCreateReturn(std::string err, bool reverted);
  virtual void TraceCreateAddressAndSetupCode();
  virtual void TraceAssertNoExistingContract();
  virtual void MarkUnimplementedOp();
  virtual void ClearReturnData();
  virtual bool NeedRT();
  virtual void TraceSetNonceForCreatedContract();
  virtual void TraceAssertNewCodeLen();
  virtual void TraceStoreNewCode();
  virtual void TraceAssertInputLen();
  virtual void TraceGasBigModExp();
  virtual void TraceRunPrecompiled(PrecompiledContract p);
  virtual void MarkNotExternalTransfer();
  virtual void MarkCompletedTrace(bool);
  virtual void ResizeMem(uint64_t size);
  virtual int GetStackSize();
  virtual int GetMemSize();
  virtual evmc::bytes32 GetTopStack();
  virtual void TraceLoadCodeAndGuardHash();
  virtual silkworm::Bytes GetReturnData();
  virtual void TraceCreateContractAccount();
};

class SimpleTryLock {
 public:
  SimpleTryLock() { locked = false; }
  bool TryLock();
  void Lock();
  void Unlock();

 private:
  std::mutex mtx;
  bool locked;
};

class GlobalCache {
 public:
  GlobalCache();
  std::shared_ptr<TxPreplay> GetTxPreplay(evmc::bytes32 txHash);
  std::shared_ptr<TxPreplay> PeekTxPreplayInNonProcess(evmc::bytes32 txHash);
  void AddTxPreplay(std::shared_ptr<TxPreplay> txPreplay);
  std::shared_ptr<PreplayResult> SetMainResult(
      uint64_t roundID, std::shared_ptr<Receipt> receipt,
      std::shared_ptr<RWRecord> rwrecord,
      std::map<evmc::address, std::shared_ptr<TxResID>> accChanges,
      std::vector<std::shared_ptr<AddrLocValue>> readDeps,
      std::shared_ptr<TxPreplay> txPreplay);
  void PauseForProcess();
  uint64_t NewRoundID();
  std::shared_ptr<SimpleTryLock> preplayCacheTryLock;
  int preplayCacheSize;
  lru_cache<evmc::bytes32, TxPreplay> preplayCache;
  uint64_t preplayRoundID{0};
  std::shared_ptr<RWMutex> preplayRoundIDMu;
  std::chrono::steady_clock preplayTimestamp;

 private:
  std::shared_ptr<TxPreplay> doPeekTxPreplay(evmc::bytes32 txHash);
};

struct ReuseTransaction {
  // uint64_t nonce;
  ReuseTransaction()
      : gasPrice(nullptr),
        gas(nullptr),
        to(nullptr),
        value(nullptr),
        txHash(nullptr) {}
  std::shared_ptr<intx::uint256> gasPrice;
  std::shared_ptr<uint64_t> gas;
  std::shared_ptr<evmc::address> to;
  std::shared_ptr<intx::uint256> value;
  std::shared_ptr<evmc::bytes32> txHash;
  // std::shared_ptr<Bytes> input;
};

class Cmpreuse {
 public:
  Cmpreuse();
  void PreplayTransaction(std::shared_ptr<Receipt> &receipt,
                          IntraBlockState &statedb, BlockHeader header,
                          uint64_t usedGas, uint64_t roundID,
                          const evmc_message &msg, const ReuseTransaction &tx);
  void setAllResults(
      std::shared_ptr<ReuseStatus> reuseStatus, uint64_t curRoundID,
      std::shared_ptr<ReuseTransaction> tx, std::shared_ptr<Receipt> receipt,
      std::shared_ptr<RWRecord> rwrecord,
      std::map<evmc::address, std::shared_ptr<TxResID>> accChanges,
      std::vector<std::shared_ptr<AddrLocValue>> readDep,
      std::shared_ptr<STrace> trace);
  std::shared_ptr<Receipt> TryCreateReicpt(IntraBlockState &statedb,
                                           BlockHeader header,
                                           std::shared_ptr<ReuseTransaction> tx,
                                           evmc_message msg);
  std::shared_ptr<GlobalCache> mSRACache;

 private:
  void reuseTransaction(std::shared_ptr<ReuseStatus> status,
                        std::shared_ptr<PreplayResult> &round,
                        IntraBlockState &statedb, BlockHeader header,
                        evmc::address to, bool NoOverMatching);
  void tryTrieCheck(std::shared_ptr<PreplayResult> &round, uint64_t &roundCount,
                    std::shared_ptr<TxPreplay> txPreplay,
                    IntraBlockState &statedb, BlockHeader header,
                    std::shared_ptr<ReuseStatus> status);
  void trieCheck(std::shared_ptr<PreplayResult> &res, uint64_t &roundCount,
                 std::shared_ptr<TxPreplay> txPreplay, IntraBlockState &statedb,
                 BlockHeader haeder);
  void tryMixCheck(std::shared_ptr<PreplayResult> &round, uint64_t &roundCount,
                   std::shared_ptr<TxPreplay> txPreplay,
                   IntraBlockState &statedb, BlockHeader header,
                   std::shared_ptr<ReuseStatus> status);
  void mixCheck(std::shared_ptr<PreplayResult> &res,
                std::shared_ptr<MixStatus> mixStatus,
                std::shared_ptr<TxPreplay> txPreplay, IntraBlockState &statedb,
                BlockHeader header);
  void tryTraceCheck(std::shared_ptr<TraceTrieSearchResult> &sr,
                     std::shared_ptr<PreplayResult> &round,
                     std::shared_ptr<TxPreplay> txPreplay,
                     IntraBlockState &statedb, BlockHeader header,
                     std::shared_ptr<ReuseStatus> status);
  std::shared_ptr<TraceTrieSearchResult> traceCheck(
      std::shared_ptr<TxPreplay> txPreplay, IntraBlockState &statedb,
      BlockHeader header);
  void setStatedb(IntraBlockState &statedb, BlockHeader header,
                  std::shared_ptr<TxPreplay> txPreplay,
                  std::shared_ptr<PreplayResult> round,
                  std::shared_ptr<ReuseStatus> status,
                  std::shared_ptr<TraceTrieSearchResult> sr);
  void setRWRecordTrie(std::shared_ptr<TxPreplay> txPreplay,
                       std::shared_ptr<PreplayResult> &round);
  std::shared_ptr<TxPreplay> addNewTx(std::shared_ptr<ReuseTransaction> tx,
                                      std::shared_ptr<RWRecord> rwrecord);

  void setMixTree(std::shared_ptr<ReuseTransaction> tx,
                  std::shared_ptr<TxPreplay> txPreplay,
                  std::shared_ptr<PreplayResult> round, bool setDelta);
  void setTraceTrie(std::shared_ptr<ReuseTransaction> tx,
                    std::shared_ptr<TxPreplay> txPreplay,
                    std::shared_ptr<PreplayResult> round,
                    std::shared_ptr<STrace> trace,
                    std::shared_ptr<ReuseStatus> reuseStatus);
};

std::shared_ptr<PreplayResTrieNode> SearchTree(
    std::shared_ptr<PreplayResTrie> trie, IntraBlockState &statedb,
    BlockHeader header);
std::shared_ptr<PreplayResTrieNode> getChild(
    std::shared_ptr<PreplayResTrieNode> cur, IntraBlockState &statedb,
    BlockHeader header);
void SearchMixTree(std::shared_ptr<PreplayResult> &round,
                   std::shared_ptr<MixStatus> mixStatus,
                   std::shared_ptr<PreplayResTrie> trie,
                   IntraBlockState &statedb, BlockHeader header);
bool CheckRChain(std::shared_ptr<RWRecord> rw, BlockHeader header);
bool CheckRState(std::shared_ptr<RWRecord> rw, IntraBlockState &statedb,
                 bool noDeltaCheck);
bool ApplyWState(IntraBlockState &statedb, evmc::address addr,
                 std::shared_ptr<WriteState> ws);
void ApplyWStates(IntraBlockState &statedb, std::shared_ptr<RWRecord> rw,
                  std::shared_ptr<MixStatus> mixStatus);
void MixApplyObjState(
    IntraBlockState &statedb, std::shared_ptr<RWRecord> rw,
    std::map<evmc::address, std::shared_ptr<WObjectWeakReference>> wobjRefs,
    std::shared_ptr<TxPreplay> txPreplay, std::shared_ptr<MixStatus> mixStatus);
void InsertMixTree(std::shared_ptr<ReuseTransaction> tx,
                   std::shared_ptr<PreplayResTrie> trie,
                   std::shared_ptr<PreplayResult> round, bool setDelta);
void insertDep2MixTree(std::shared_ptr<PreplayResTrieNode> cur,
                       int readDepIndex, int detailDepIndex,
                       std::map<ReuseTracerInfo, bool> &fieldHitDep,
                       std::map<evmc::address, bool> &addrHitDep,
                       std::map<evmc::address, bool> &depCheckedAddr, int noHit,
                       std::vector<std::shared_ptr<PreplayResTrieNode>> &leaves,
                       std::shared_ptr<uint> newNodeCount,
                       std::shared_ptr<PreplayResult> round,
                       std::shared_ptr<ReuseTransaction> tx,
                       bool isExternalTransfer);
std::shared_ptr<PreplayResTrieNode> insertNode(
    std::shared_ptr<PreplayResTrieNode> cur, std::shared_ptr<AddrLocValue> alv,
    int index, bool &isNew);
void insertDetail2MixTree(
    std::shared_ptr<PreplayResTrieNode> cur, int readDepIndex,
    int detailDepIndex, std::map<ReuseTracerInfo, bool> &fieldHitDep,
    std::map<evmc::address, bool> &addrHitDep,
    std::map<evmc::address, bool> &depCheckedAddr, int noHit,
    std::vector<std::shared_ptr<PreplayResTrieNode>> &leaves,
    std::shared_ptr<uint> newNodeCount, std::shared_ptr<PreplayResult> round,
    std::shared_ptr<ReuseTransaction> tx, bool isExternalTransfer);
void InsertRecord(std::shared_ptr<PreplayResTrie> trie,
                  std::shared_ptr<PreplayResult> round);
}  // namespace silkworm