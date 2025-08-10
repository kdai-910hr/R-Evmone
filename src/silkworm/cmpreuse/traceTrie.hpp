#pragma once
// #include "reuseTracer.hpp"
#include <sys/types.h>

#include <any>
#include <cstdint>
#include <memory>
#include <vector>

#include "cmptypes/types.hpp"
#include "evmc/evmc.hpp"
#include "reuseTracerTypes.hpp"
#include "silkworm/cmpreuse/cmptypes/tracerTypes.hpp"
#include "silkworm/cmpreuse/reuseTracer.hpp"
#include "silkworm/cmpreuse/reuseTracerOpFuncs.hpp"
#include "silkworm/common/base.hpp"
#include "silkworm/state/delta.hpp"
#include "silkworm/state/intra_block_state.hpp"
#include "silkworm/types/block.hpp"
#include "silkworm/types/transaction.hpp"

namespace silkworm {
struct Statement;
struct AddrLocation;
struct RegisterFile;
struct MultiTypedValue;
struct OpDef;
struct TraceStatus;
struct PreplayResult;
struct ExecEnv;
struct ReuseTransaction;
struct StoreInfo;
class TxPreplay;
class TxResID;
class GlobalCache;
class AccountSearchTrieNode;
class FieldSearchTrieNode;
class ReuseStatus;
class SpecializationStats;
class RWRecord;
class OpSearchTrieNode;
using TxResIDMap = std::map<evmc::address, std::shared_ptr<TxResID>>;
enum ReuseTracerInfo : int;

extern std::shared_ptr<TxResID> DEFAULT_TXRESID;

struct SRefCount {
  uint refCount{0};
  uint GetRefCount();
  uint SRemoveRef();
  uint AddRef();
};

struct ReadState {
  ReadState()
      : balance(nullptr),
        nonce(nullptr),
        codeHash(nullptr),
        exist(nullptr),
        empty(nullptr) {}
  std::shared_ptr<intx::uint256> balance;
  std::shared_ptr<uint64_t> nonce;
  std::shared_ptr<evmc::bytes32> codeHash;
  std::shared_ptr<bool> exist;
  std::shared_ptr<bool> empty;
  std::map<evmc::bytes32, evmc::bytes32> storage;
  std::map<evmc::bytes32, evmc::bytes32> committedStorage;
};

struct ReadChain {
  ReadChain()
      : coinbase(nullptr),
        timestamp(nullptr),
        number(nullptr),
        difficulty(nullptr),
        gasLimit(nullptr) {}
  std::map<uint64_t, evmc::bytes32> blockHash;
  std::shared_ptr<evmc::address> coinbase;
  std::shared_ptr<intx::uint256> timestamp;
  std::shared_ptr<intx::uint256> number;
  std::shared_ptr<intx::uint256> difficulty;
  std::shared_ptr<uint64_t> gasLimit;
};

struct WriteState {
  WriteState()
      : balance(nullptr), nonce(nullptr), code(nullptr), suicided(nullptr) {}
  std::shared_ptr<intx::uint256> balance;
  std::shared_ptr<uint64_t> nonce;
  std::shared_ptr<Bytes> code;
  std::map<evmc::bytes32, evmc::bytes32> dirtyStorage;
  std::shared_ptr<bool> suicided;
  int itemCount{0};
};

typedef std::vector<std::shared_ptr<Statement>> (*PassFunc)(
    std::vector<std::shared_ptr<Statement>>);

std::vector<std::shared_ptr<Statement>> reversedStatements(
    std::vector<std::shared_ptr<Statement>> inputs);
std::vector<std::shared_ptr<Statement>> ExecutePass(
    PassFunc pass, std::vector<std::shared_ptr<Statement>> stats);
std::vector<std::shared_ptr<Statement>> EliminatedRevertedStore(
    std::vector<std::shared_ptr<Statement>> inputs);
std::vector<std::shared_ptr<Statement>> EliminatedRedundantStore(
    std::vector<std::shared_ptr<Statement>> inputs);
std::vector<std::shared_ptr<Statement>> EliminatedSuicidedStore(
    std::vector<std::shared_ptr<Statement>> inputs);
std::vector<std::shared_ptr<Statement>> EliminatedUnusedStore(
    std::vector<std::shared_ptr<Statement>> inputs);
std::vector<std::shared_ptr<Statement>> PushAllStoresToBottom(
    std::vector<std::shared_ptr<Statement>> inputs);
std::vector<std::shared_ptr<Statement>> PushLoadReadComputationDownToFirstUse(
    std::vector<std::shared_ptr<Statement>> inputs);
void GetLRSL(std::vector<std::shared_ptr<Statement>> stats, uint &loadCount,
             uint &readCount, uint &storeCount, uint &logCount);

bool Equals(std::vector<uint> v, std::vector<uint> other);
bool IsSuperSetOf(std::vector<uint> v, std::vector<uint> other);
void AssertIncreasingDep(std::vector<uint> v);
void MergeInputDependenciesWithPreallocation(
    std::vector<uint> &ret, std::vector<std::vector<uint>> deps);
std::vector<uint> MergeInputDependencies(std::vector<std::vector<uint>> deps);
void SetDiffWithPreallocation(std::vector<uint> v, std::vector<uint> other,
                              std::vector<uint> &ret);
std::vector<uint> SetDiff(std::vector<uint> v, std::vector<uint> other);
void AllocateVirtualRegisterForNonConstVariables(
    std::vector<std::shared_ptr<Statement>> stats,
    std::map<uint32_t, uint> &registerMapping, uint &highestIndex);

class STrace {
 public:
  STrace(std::vector<std::shared_ptr<Statement>> stats_,
         std::shared_ptr<SpecializationStats> specializationStats_);
  std::vector<std::shared_ptr<Statement>> Stats;
  std::vector<std::shared_ptr<Statement>> CrosscheckStats;
  std::map<uint32_t, uint> RAlloc;
  uint RegisterFileSize;
  std::map<uint, uint> LastUse;
  std::map<uint32_t, std::vector<uint>> VariableInputFieldDependencies;
  std::map<uint, std::vector<uint>> SNodeInputFieldDependencies;
  std::map<uint32_t, std::vector<uint>> VariableInputAccountDependencies;
  std::map<uint, std::vector<uint>> SNodeInputAccountDependencies;
  std::vector<uint> RLNodeIndices;
  std::map<uint, bool> RLNodeSet;
  std::vector<uint> ANodeIndices;
  std::map<uint, bool> ANodeSet;
  std::map<uint, uint> ANodeIndexToAccountIndex;
  std::map<uint, std::any> AccountIndexToAddressOrRId;  // evmc::address or uint
  std::vector<uint> StoreAccountIndices;
  std::map<uint, std::vector<uint>> StoreAccountIndexToStoreFieldDependencies;
  std::map<uint, std::vector<uint>> StoreAccountIndexToStoreAccountDependencies;
  std::map<uint, std::vector<uint>> StoreAccountIndexToStoreVarRegisterIndices;
  std::map<uint, uint> RLNodeIndexToAccountIndex;
  std::map<uint, uint> RLNodeIndexToFieldIndex;
  std::map<uint, uint> FieldIndexToRLNodeIndex;
  std::vector<uint> TLNodeIndices;
  std::map<uint, bool> TLNodeSet;
  uint FirstStoreNodeIndex;
  std::vector<uint> JSPIndices;
  std::map<uint, bool> JSPSet;
  std::map<uint, uint> StoreNodeIndexToStoreAccountIndex;
  bool computed;
  std::shared_ptr<SpecializationStats> specializationStats;

  void MeasureSpecializationStats();
  std::shared_ptr<STrace> ShallowCopyAndExtendTrace(std::shared_ptr<STrace> st);
  void CalculateInputDependencies();
  void FindOutJumpStartingPoints();
  void ComputeDepAndJumpInfo();
  std::shared_ptr<RWRecord> GenerateRWRecord(
      IntraBlockState &db, std::shared_ptr<RegisterFile> registers);
};

struct RegisterFile {
  RegisterFile(uint cap) : firstSectionSize(1), size(1), capacity(cap) {
    firstSection.reserve(cap);
    secondSection.reserve(cap);
    firstSection.push_back(0);
  }
  uint cap();
  std::any Get(uint index);
  void AppendRegister(uint index, std::any val);
  void ApplySnapshot(std::shared_ptr<RegisterFile> snapshot);
  void AppendSegment(uint index, std::vector<std::any> seg);
  void AssertSnapshotEqual(std::shared_ptr<RegisterFile> other);
  void AssertEqualRegisterValue(std::any a, std::any b);
  std::vector<std::any> Slice(uint l, uint r);
  std::vector<std::any> firstSection;  // std::any is pointer
  uint firstSectionSize;
  std::vector<std::any> secondSection;
  uint size;
  uint capacity;
  bool firstSectionSealed{false};
  bool isSnapshot{false};
};

class SNode : public SRefCount {
 public:
  SNode(std::shared_ptr<Statement> s, uint nodeIndex,
        std::shared_ptr<STrace> st, std::shared_ptr<SNode> prev,
        std::string prevGuardKey);
  SNode(){};
  std::shared_ptr<OpDef> op;
  uint64_t opSeq;
  std::vector<std::any> inputVals;
  std::vector<uint> inputRegisterIndices;
  uint outputRegisterIndex;
  std::shared_ptr<Statement> statement;
  std::shared_ptr<SNode> next;
  std::map<std::string, std::shared_ptr<SNode>> guardedNext;
  uint seq;
  int beforeNextGuardNewRegisterSize{0};
  ReuseTracerInfo field{-1};
  std::map<std::string, uint> fieldValueToID;
  std::any fastFieldValueToID;  // std::map<std::any, uint>
  std::map<std::string, uint> accountValueToID;
  std::any fastAccountValueToID;
  bool isANode{false};
  bool isTLNode{false};
  bool isRLNode{false};
  bool isJSPNode{false};
  uint accountIndex{0};
  uint fieldIndex{0};
  std::vector<uint> fieldDependencies;
  std::vector<uint> fieldDependenciesExcludingSelfAccount;
  std::vector<std::shared_ptr<Statement>> fieldDependcyStatements;
  std::vector<uint> accountDependencies;
  std::vector<uint> accountDependenciesExcludingSelfAccount;
  // jumphead
  std::shared_ptr<OpSearchTrieNode> jumpHead;
  std::shared_ptr<SNode> prev;
  std::string prevGuardKey;
  uint beforeRegisterSize{0};
  uint beforeFieldHistorySize{0};
  uint beforeAccountHistorySize{0};
  std::shared_ptr<StoreInfo> roundResults;
  std::any GetInputVal(uint index, std::shared_ptr<RegisterFile> registers);
  std::any FastGetFVal(std::shared_ptr<AddrLocation> addrLoc,
                       std::shared_ptr<ExecEnv> env);
  void AddStoreInfo(std::shared_ptr<PreplayResult> round,
                    std::shared_ptr<STrace> trace);
  void RemoveRef(uint64_t roundID);
  uint FastGetOrLoadAccountValueID(
      std::shared_ptr<ExecEnv> env, std::shared_ptr<AddrLocation> addrLoc,
      std::shared_ptr<RegisterFile> accountHistory,
      std::shared_ptr<RegisterFile> accountValHistory, bool &isNew);
  uint DispatchBasedFastLoadFieldValueID(
      std::shared_ptr<ExecEnv> env, std::shared_ptr<AddrLocation> addrLoc,
      std::shared_ptr<RegisterFile> fieldHistory);
  std::any Execute(std::shared_ptr<ExecEnv> env,
                   std::shared_ptr<RegisterFile> registers);
  uint GetOrLoadAccountValueID(std::shared_ptr<ExecEnv> env,
                               std::shared_ptr<RegisterFile> registers,
                               std::shared_ptr<RegisterFile> accountHistory,
                               bool &ok);
  uint LoadFieldValueID(std::shared_ptr<ExecEnv> env,
                        std::shared_ptr<RegisterFile> registers,
                        std::shared_ptr<RegisterFile> fieldHistory,
                        std::any &val);
  std::shared_ptr<SNode> GetNextNode(std::shared_ptr<RegisterFile> registers);

 private:
  std::any executeWithoutCreateMTV(std::shared_ptr<ExecEnv> env,
                                   std::shared_ptr<RegisterFile> registers);
};

struct RoundMapping {
  std::map<std::string, std::vector<std::shared_ptr<PreplayResult>>>
      accountDepsToRounds;
  std::map<std::string, std::vector<std::shared_ptr<PreplayResult>>>
      fieldDepsToRounds;
  std::map<std::string, std::vector<std::shared_ptr<PreplayResult>>>
      storeValuesToRounds;
  std::map<std::string, std::string> accountDepsToFieldDeps;
  std::map<std::string, std::string> fieldDepsTpStoreValues;
};

struct StoreInfo {
  void AddRound(std::shared_ptr<PreplayResult> round);
  void SetupRoundMapping(std::shared_ptr<RegisterFile> registers,
                         std::shared_ptr<RegisterFile> accounts,
                         std::shared_ptr<RegisterFile> fields,
                         std::shared_ptr<PreplayResult> round);
  void AddAccountMatchMapping(std::shared_ptr<STrace> trace);
  void ClearRound(uint64_t roundID);

  std::vector<std::shared_ptr<PreplayResult>> rounds;
  std::map<uint, std::any> accountIndexToAddressOrRId;
  std::vector<uint> storeAccountIndices;
  std::map<uint, std::vector<uint>> storeAccountIndexToStoreFieldDependencies;
  std::map<uint, std::vector<uint>> storeAccountIndexToStoreAccountDependencies;
  std::map<uint, std::vector<uint>> storeAccountIndexToStoreVarRegisterIndices;
  std::map<uint, std::map<uint, std::shared_ptr<RoundMapping>>>
      storeAccountIndexToAVIdToRoundMapping;
  std::map<uint, uint> storeNodeIndexToAccountIndex;
};

class TraceTrieSearchResult {
 public:
  TraceTrieSearchResult()
      : node(nullptr),
        registers(nullptr),
        fieldHistory(nullptr),
        accountHistory(nullptr),
        env(nullptr),
        storeInfo(nullptr),
        round(nullptr),
        traceStatus(nullptr) {}
  std::shared_ptr<SNode> node;
  bool hit{false};
  bool aborted{false};
  std::shared_ptr<RegisterFile> registers;
  std::shared_ptr<RegisterFile> fieldHistory;
  std::shared_ptr<RegisterFile> accountHistory;
  std::shared_ptr<RegisterFile> accountValHistory;
  std::shared_ptr<ExecEnv> env;
  std::vector<std::shared_ptr<PreplayResult>> accountLaneRounds;
  std::vector<std::shared_ptr<PreplayResult>> fieldLaneRounds;
  std::shared_ptr<StoreInfo> storeInfo;
  std::shared_ptr<PreplayResult> round;
  std::map<uint, bool> accountIndexToAppliedWObject;
  std::shared_ptr<TraceStatus> traceStatus;
  TxResIDMap ApplyStores(std::shared_ptr<TxPreplay> txPreplay,
                         std::shared_ptr<TraceStatus> traceStatus,
                         bool noOvermatching);
  TxResIDMap _ApplyStores(std::shared_ptr<TxPreplay> txPreplay,
                          std::shared_ptr<TraceStatus> traceStatus,
                          bool noOvermatching);

 private:
  TxResIDMap applyWObjects(std::shared_ptr<TxPreplay> txPreplay,
                           bool noOvermatching);
  evmc::address getAddress(uint si);
  uint getAVId(uint si);
  std::vector<std::shared_ptr<PreplayResult>> getMatchedRounds(
      uint si, std::vector<std::shared_ptr<PreplayResult>> rounds,
      std::shared_ptr<RoundMapping> rm, uint aVId);
  void applyObjectInRounds(
      std::shared_ptr<TxPreplay> txPreplay,
      std::vector<std::shared_ptr<PreplayResult>> rounds, evmc::address addr,
      std::map<evmc::address, std::shared_ptr<TxResID>> resMap, uint si,
      uint aVId);
};

struct TrieRoundRefNodes {
  TrieRoundRefNodes() : round(nullptr), next(nullptr), roundPathID(nullptr) {}
  std::vector<std::shared_ptr<SNode>> refNodes;
  uint64_t roundID{0};
  std::shared_ptr<PreplayResult> round;
  std::shared_ptr<TrieRoundRefNodes> next;
  std::shared_ptr<void> roundPathID;
};

class TraceTrie {
 public:
  TraceTrie(std::shared_ptr<ReuseTransaction> tx)
      : head(nullptr),
        tx(tx),
        accountHead(nullptr),
        fieldHead(nullptr),
        roundRefNodesHead(nullptr),
        roundRefNodesTail(nullptr) {}
  // TraceTrie(){};
  void InsertTrace(std::shared_ptr<STrace> trace,
                   std::shared_ptr<PreplayResult> round,
                   std::shared_ptr<TraceTrieSearchResult> result,
                   std::shared_ptr<ReuseStatus> reuseStatus);
  std::shared_ptr<TraceTrieSearchResult> SearchTraceTrie(
      IntraBlockState &statedb, BlockHeader header,
      std::shared_ptr<GlobalCache> globalCache);
  std::shared_ptr<SNode> OpLaneJump(
      std::shared_ptr<OpSearchTrieNode> jNode, std::shared_ptr<SNode> node,
      std::shared_ptr<RegisterFile> accountHistory,
      std::shared_ptr<RegisterFile> fieldHistory,
      std::shared_ptr<RegisterFile> registers,
      std::shared_ptr<SNode> beforeJumpNode,
      std::shared_ptr<TraceStatus> traceStatus, bool noOvermatching);
  void UpdateTraceSize(uint size);
  void Preallocate(uint size);
  void TrackRoundRefNodes(std::vector<std::shared_ptr<SNode>> refNodes,
                          uint newNodeCount,
                          std::shared_ptr<PreplayResult> round,
                          std::shared_ptr<void> roundPathID);
  void GCRoundNodes();
  uint RemoveRoundRef(std::shared_ptr<TrieRoundRefNodes> rf);
  std::shared_ptr<SNode> head;
  std::shared_ptr<ReuseTransaction> tx;
  uint pathCount{0};
  uint registerSize{0};
  std::shared_ptr<AccountSearchTrieNode> accountHead;
  std::shared_ptr<FieldSearchTrieNode> fieldHead;
  std::vector<std::shared_ptr<ExecEnv>> preAllocatedExecEnvs;
  std::vector<std::shared_ptr<RegisterFile>> preAllocatedHistory;
  std::vector<std::shared_ptr<RegisterFile>> preAllocatedRegisters;
  std::shared_ptr<TrieRoundRefNodes> roundRefNodesHead;
  std::shared_ptr<TrieRoundRefNodes> roundRefNodesTail;
  uint refedRoundCount{0};
  int64_t trieNodeCount{0};
  int64_t totalTraceCount{0};
  int64_t largestDetailReadSetID{0};
  std::map<std::shared_ptr<void>, int> roundCountByPathID;

 private:
  std::shared_ptr<SNode> insertStatement(
      std::shared_ptr<SNode> pNode, std::string &guardKey,
      std::shared_ptr<Statement> s, uint nodeIndex,
      std::shared_ptr<STrace> trace,
      std::shared_ptr<TraceTrieSearchResult> result);
  void searchAccountLane(
      std::shared_ptr<SNode> &node, std::shared_ptr<FieldSearchTrieNode> &fnode,
      std::vector<std::shared_ptr<PreplayResult>> &accountLaneRounds, bool &ok,
      std::shared_ptr<AccountSearchTrieNode> aNode,
      std::shared_ptr<ExecEnv> env, std::shared_ptr<RegisterFile> registers,
      std::shared_ptr<RegisterFile> accountHistory,
      std::shared_ptr<RegisterFile> accountValHistory,
      std::shared_ptr<RegisterFile> fieldHistory,
      std::shared_ptr<TraceStatus> traceStatus);
  void searchFieldLane(
      std::shared_ptr<FieldSearchTrieNode> &fNode, std::shared_ptr<SNode> &node,
      std::vector<std::shared_ptr<PreplayResult>> &fieldLaneRounds, bool &ok,
      std::shared_ptr<FieldSearchTrieNode> fStart,
      std::shared_ptr<SNode> nStart, std::shared_ptr<ExecEnv> env,
      std::shared_ptr<RegisterFile> registers,
      std::shared_ptr<RegisterFile> accountHistory,
      std::shared_ptr<RegisterFile> accountValHistory,
      std::shared_ptr<RegisterFile> fieldHistory,
      std::shared_ptr<TraceStatus> traceStatus);
  std::shared_ptr<SNode> searchOpLane(
      std::shared_ptr<SNode> nStart, std::shared_ptr<ExecEnv> env,
      std::shared_ptr<RegisterFile> accountHistory,
      std::shared_ptr<RegisterFile> accountValHistory,
      std::shared_ptr<RegisterFile> fieldHistory,
      std::shared_ptr<RegisterFile> registers,
      std::shared_ptr<TraceStatus> traceStatus, bool noOvermatching, bool &hit);
};

class AccountNodeJumpDef : public SRefCount {
 public:
  AccountNodeJumpDef()
      : dest(nullptr),
        registerSnapshot(nullptr),
        fieldHistorySnapshot(nullptr),
        inJumpNode(nullptr) {}
  void RemoveRef();
  std::shared_ptr<AccountSearchTrieNode> dest;
  std::shared_ptr<RegisterFile> registerSnapshot;
  std::shared_ptr<RegisterFile> fieldHistorySnapshot;
  std::shared_ptr<AccountSearchTrieNode> inJumpNode;
  uint inJumpAVId{0};
};

class AccountSearchTrieNode
    : public SRefCount,
      public std::enable_shared_from_this<AccountSearchTrieNode> {
 public:
  AccountSearchTrieNode(std::shared_ptr<SNode> node);
  void RemoveRef(uint64_t roundID);
  std::shared_ptr<AccountNodeJumpDef> GetOrCrewateAJumpDef(uint vid);
  std::shared_ptr<AccountNodeJumpDef> GetAJumpDef(uint vid);
  void SetAddrLoc(std::shared_ptr<RegisterFile> registers);

  std::shared_ptr<SNode> lRNode;
  std::vector<std::shared_ptr<AccountNodeJumpDef>> jumpTable;
  std::shared_ptr<FieldSearchTrieNode> exit_;
  std::vector<std::shared_ptr<PreplayResult>> rounds;
  std::shared_ptr<AddrLocation> addrLoc;
  bool isStore;
  bool isLoad;
  bool isRead;

 private:
  void getOrCreateJumpDef(std::vector<std::shared_ptr<AccountNodeJumpDef>> &jt,
                          std::shared_ptr<AccountNodeJumpDef> &jd, uint vid);
  std::shared_ptr<AddrLocation> getAddrLoc(
      std::shared_ptr<RegisterFile> registers);
};

class FieldNodeJumpDef : public SRefCount {
 public:
  FieldNodeJumpDef()
      : dest(nullptr), registerSnapshot(nullptr), inJumpNode(nullptr) {}
  std::shared_ptr<FieldSearchTrieNode> dest;
  std::shared_ptr<RegisterFile> registerSnapshot;
  std::vector<std::any> fieldHistorySegment;
  std::shared_ptr<FieldSearchTrieNode> inJumpNode;
  uint inJumpAVId{0};
  bool isAJump{false};
};

class FieldSearchTrieNode : public SRefCount {
 public:
  FieldSearchTrieNode() : lRNode(nullptr), exit_(nullptr), addrLoc(nullptr) {}
  std::shared_ptr<FieldNodeJumpDef> GetAJumpDef(uint avid);
  std::shared_ptr<FieldNodeJumpDef> GetFJumpDef(uint fvid);
  std::shared_ptr<SNode> lRNode;
  std::vector<std::shared_ptr<FieldNodeJumpDef>> aJumpTable;
  std::vector<std::shared_ptr<FieldNodeJumpDef>> fJumpTable;
  std::shared_ptr<SNode> exit_;
  std::vector<std::shared_ptr<PreplayResult>> rounds;
  std::shared_ptr<AddrLocation> addrLoc;
  bool isStore{false};
  bool isLoad{false};
  bool isRead{false};

 private:
  std::shared_ptr<FieldNodeJumpDef> getJumpDef(
      std::vector<std::shared_ptr<FieldNodeJumpDef>> table, uint vid);
};

class OpNodeJumpDef : public SRefCount {
 public:
  OpNodeJumpDef() : dest(nullptr), next(nullptr), inJumpNode(nullptr) {}
  std::shared_ptr<SNode> dest;
  std::shared_ptr<OpSearchTrieNode> next;
  std::vector<std::any> registerSegment;
  std::vector<std::any> fieldHistorySegment;
  std::shared_ptr<OpSearchTrieNode> inJumpNode;
  std::vector<uint> inJumpKey;
  uint inJumpVId{0};
};

class OpSearchTrieNode : public SRefCount {
 public:
  OpSearchTrieNode() : opNode(nullptr), exit_(nullptr) {}
  OpSearchTrieNode(std::shared_ptr<SNode> node)
      : opNode(node), exit_(nullptr) {}
  std::shared_ptr<OpNodeJumpDef> GetMapJumpDef(
      std::shared_ptr<std::vector<uint>> key) {
    if (vIndices.size() == 1) {
      auto fVId = (*key)[0];
      if (fVId >= static_cast<uint>(jumpTable.size())) {
        return nullptr;
      } else {
        return jumpTable[fVId];
      }
    }
    return jumpMap[*key];
  }

  std::shared_ptr<SNode> opNode;
  bool isAccountJump{false};
  std::shared_ptr<OpNodeJumpDef> exit_;
  std::vector<uint> vIndices;
  std::map<std::vector<uint>, std::shared_ptr<OpNodeJumpDef>> jumpMap;
  std::vector<std::shared_ptr<OpNodeJumpDef>> jumpTable;
};

std::any GetStatementOutputVal(std::shared_ptr<Statement> s,
                               std::shared_ptr<RegisterFile> registers,
                               std::map<uint32_t, uint> registerMapping);
std::shared_ptr<MultiTypedValue> GetStatementOutputMultiTypeVal(
    std::shared_ptr<Statement> s, std::shared_ptr<RegisterFile> registers,
    std::map<uint32_t, uint> registerMapping);
std::any GetStatementInputVal(std::shared_ptr<Statement> s, int inputIndex,
                              std::shared_ptr<RegisterFile> registers,
                              std::map<uint32_t, uint> registerMapping);
std::shared_ptr<MultiTypedValue> GetStatementInputMultiTypeVal(
    std::shared_ptr<Statement> s, int inputIndex,
    std::shared_ptr<RegisterFile> registers,
    std::map<uint32_t, uint> registerMapping);
std::string GetGuardKey(std::any a);
std::any AccountValueToID(ReuseTracerInfo field);
std::any FieldValueToID(ReuseTracerInfo field);

void GetDepsKey(std::vector<uint> depIndices,
                std::shared_ptr<RegisterFile> history, std::string &key,
                bool &ok);
std::string GetValsKey(std::vector<uint> valRegisterIds,
                       std::shared_ptr<RegisterFile> registers);
void AssertAAMapEqual(std::map<uint, std::any> a, std::map<uint, std::any> b);
void AssertUArrayEqual(std::vector<uint> indices, std::vector<uint> indices2);
void AssertADMapEqual(std::map<uint, std::vector<uint>> a,
                      std::map<uint, std::vector<uint>> b);
void AssertUUMapEqual(std::map<uint, uint> a, std::map<uint, uint> b);
void _removeRound(std::vector<std::shared_ptr<PreplayResult>> rounds,
                  uint64_t roundID);
std::shared_ptr<PreplayResult> GetFirstNonEmptyRound(
    std::vector<std::shared_ptr<PreplayResult>> rounds);
std::vector<uint> GetOpJumpKey(std::shared_ptr<RegisterFile> rf,
                               std::vector<uint> indices, bool &ok);
}  // namespace silkworm