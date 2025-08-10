#pragma once
#include <any>
#include <cstdint>
#include <intx/intx.hpp>
#include <iostream>
#include <memory>
#include <mutex>
#include <string>

#include "evmc/evmc.hpp"
#include "silkworm/cmpreuse/cmptypes/tracerTypes.hpp"
#include "silkworm/cmpreuse/reuseTracer.hpp"
#include "silkworm/cmpreuse/reuseTracerOpFuncs.hpp"
#include "silkworm/cmpreuse/reuseTracerTypes.hpp"
#include "silkworm/cmpreuse/reuseTracerWorld.hpp"
#include "silkworm/cmpreuse/traceTrie.hpp"
#include "silkworm/common/lru_cache.hpp"
#include "silkworm/state/intra_block_state.hpp"
#include "silkworm/types/account.hpp"
#include "silkworm/types/receipt.hpp"
#include "silkworm/types/transaction.hpp"

namespace silkworm {
struct PreplayResult;
struct ReadState;
struct WriteState;
struct ReadChain;
struct ReadDep;
struct ReadDetail;
struct MultiTypedValue;
struct WObjectWeakReference;
struct ReuseTransaction;
struct AddrLocation;
class TraceTrieSearchResult;
class SimpleTryLock;
class PreplayResults;
class TraceTrie;
class PreplayResTrieNode;
class STrace;

enum ReuseTracerInfo : int {
  Blockhash,
  Coinbase,
  Timestamp,
  Number,
  Difficulty,
  GasLimit,
  Balance,
  Nonce,
  CodeHash,
  Exist,
  Empty,
  Code,
  Storage,
  CommittedStorage,
  Dependence,
  Suicided,
  MinBalance,
  CodeSize,
  FieldTotalSize
};

std::string ReuseTracerInfoToString(ReuseTracerInfo f);
enum ReuseBaseStatus : int { Fail, NoPreplay, Hit, Miss, Unknown, Undefined };
std::string ReuseBaseStatusToString(ReuseBaseStatus f);
enum HitType : int { TrieHit, DepHit, MixHit, DeltaHit, TraceHit };
std::string HitTypeToString(HitType f);
enum HitSubType : int {
  AllDepHit,
  AllDetailHit,
  PartialHit,
  AllDeltaHit,
  PartialDeltaHit,
  NotMixHit,
  OpHit
};
std::string HitSubTypeToString(HitSubType t);
enum MissType : int { TraceMiss, MixMiss, NoMatchMiss };
std::string MissTypeToString(MissType t);

struct TraceStatus {
  HitSubType traceHitType{-1};
  std::shared_ptr<TraceTrieSearchResult> searchResult;
  uint64_t executedNodes{0};
  uint64_t executedInputNodes{0};
  uint64_t executedOutputNodes{0};
  uint64_t executedChainInputNodes{0};
  uint64_t opLaneSuccessfulJumps{0};
  uint64_t chainReadUnknownCount{0};
  uint64_t accountReadCount{0};
  uint64_t accountReadUnknownCount{0};
  uint64_t fieldPotentialReadCount{0};
  uint64_t accountWrittenCount{0};
  uint64_t fieldActualReadCount{0};
  uint64_t fieldActualWrittenCount{0};
  uint64_t fieldPotentialWrittenCount{0};
  uint64_t fieldActualReadInputNodes{0};
  uint64_t fieldReadUnknownCount{0};
  uint64_t totalNodes{0};
  uint64_t totalOpNodes{0};
  uint64_t totalOpLaneAJumps{0};
  uint64_t totalOpLaneFailedAJumps{0};
  uint64_t totalOpLaneFJumps{0};
  uint64_t totalOpLaneFailedFJumps{0};
  uint64_t totalOpLaneAJumpKeys{0};
  uint64_t totalOpLaneFJumpKeys{0};
  uint64_t totalAccountLaneJumps{0};
  uint64_t totalAccountLaneJumpKeys{0};
  uint64_t totalAccountLaneFailedJumps{0};
  uint64_t totalFieldLaneAJumps{0};
  uint64_t totalFieldLaneAJumpKeys{0};
  uint64_t totalFieldLaneFailedAJumps{0};
  uint64_t totalFieldLaneFJumps{0};
  uint64_t totalFieldLaneFJumpKeys{0};
  uint64_t totalFieldLaneFailedFJumps{0};
  int64_t totalTraceCount{0};
  std::shared_ptr<void> hitPathId;
  int pathCount{0};
  int roundCount{0};
};

bool IsChainField(int f);

class TxResID : public std::enable_shared_from_this<TxResID> {
 public:
  TxResID(evmc::bytes32 txHash, uint64_t roundID)
      : txhash(std::make_shared<evmc::bytes32>(txHash)), roundID(roundID) {
    std::string out(32 * 2 + 2, '\0');
    static const char* kHexDigits{"0123456789abcdef"};
    char* dest{&out[0]};
    *dest++ = '0';
    *dest++ = 'x';
    for (int i = 0; i < 32; i++) {
      *dest++ = kHexDigits[txHash.bytes[i] >> 4];
      *dest++ = kHexDigits[txHash.bytes[i] & 0x0f];
    }
    hash = std::make_shared<std::string>(out);
  }
  TxResID() {}
  std::shared_ptr<std::string> Hash();
  std::shared_ptr<TxResID> Copy();
  std::string String();
  std::shared_ptr<evmc::bytes32> txhash;
  uint64_t roundID;
  std::shared_ptr<std::string> hash;
};

struct AddrLocation : public std::enable_shared_from_this<AddrLocation> {
  evmc::address address{};
  ReuseTracerInfo field{-1};
  std::any loc;  // no pointer

  std::shared_ptr<AddrLocation> Copy();
  std::string String();
};

struct AddrLocValue {
  std::shared_ptr<AddrLocation> addLoc;
  std::any value;  // not pointer
  AddrLocValue(std::shared_ptr<AddrLocation> AddLoc, std::any Value)
      : addLoc(AddLoc), value(Value) {}
};

struct ReadDetail {
  std::vector<std::shared_ptr<AddrLocValue>> readDetailSeq;
  std::vector<std::shared_ptr<AddrLocValue>> readAddressAndBlockSeq;
  bool isBlockNumberSensitive{false};
};

class RWRecord {
 public:
  RWRecord(std::map<evmc::address, std::shared_ptr<ReadState>> rstate,
           std::shared_ptr<ReadChain> rchain,
           std::map<evmc::address, std::shared_ptr<WriteState>> wstate,
           std::shared_ptr<ReadDetail> rdetail, bool failed);
  RWRecord()
      : readDetail(std::make_shared<ReadDetail>()),
        rChain(std::make_shared<ReadChain>()),
        round(nullptr) {}

  evmc::bytes32 rWHash;
  std::mutex iterMu;
  std::map<evmc::address, std::shared_ptr<ReadState>> rState;
  std::shared_ptr<ReadDetail> readDetail;
  std::shared_ptr<ReadChain> rChain;
  std::map<evmc::address, std::shared_ptr<WriteState>> wState;
  bool failed{false};
  bool hashed{false};
  std::shared_ptr<PreplayResult> round;
};

struct ReadDep {
  evmc::bytes32 basedBlockHash;
  bool isNoDep;
  uint64_t roundID;
  std::shared_ptr<RWRecord> rWRecord;
  ReadDep(evmc::bytes32 basedBlockHash, bool isNoDep, uint64_t roundID,
          std::shared_ptr<RWRecord> rWRecord)
      : basedBlockHash(basedBlockHash),
        isNoDep(isNoDep),
        roundID(roundID),
        rWRecord(rWRecord) {}
};

struct PreplayResult {
  PreplayResult()
      : txHash(nullptr),
        gasPrice(nullptr),
        txResID(nullptr),
        receipt(std::make_shared<Receipt>()),
        rWRecord(std::make_shared<RWRecord>()),
        trace(nullptr) {}
  std::shared_ptr<evmc::bytes32> txHash;
  uint64_t roundID{0};
  std::shared_ptr<intx::uint256> gasPrice;
  std::shared_ptr<TxResID> txResID;
  std::shared_ptr<Receipt> receipt;
  std::shared_ptr<RWRecord> rWRecord;
  std::map<evmc::address, std::shared_ptr<WObjectWeakReference>>
      wObjectWeakRefs;
  std::map<evmc::address, std::shared_ptr<TxResID>> accChanges;
  std::chrono::steady_clock::time_point timestamp;
  std::vector<std::shared_ptr<AddrLocValue>> readDepSeq;
  int64_t filled{0};
  std::shared_ptr<STrace> trace;
};

struct PreplayResTrieRoundNodes {
  PreplayResTrieRoundNodes() : round(nullptr), next(nullptr) {}
  PreplayResTrieRoundNodes(
      std::vector<std::shared_ptr<PreplayResTrieNode>> leafNodes,
      uint64_t roundID, std::shared_ptr<PreplayResult> round,
      std::shared_ptr<PreplayResTrieRoundNodes> next)
      : leafNodes(leafNodes), roundID(roundID), round(round), next(next) {}
  std::vector<std::shared_ptr<PreplayResTrieNode>> leafNodes;
  uint64_t roundID{0};
  std::shared_ptr<PreplayResult> round;
  std::shared_ptr<PreplayResTrieRoundNodes> next;
};

class PreplayResTrieNode
    : public std::enable_shared_from_this<PreplayResTrieNode> {
 public:
  PreplayResTrieNode()
      : nodeType(nullptr),
        detailChild(nullptr),
        parent(nullptr),
        round(nullptr) {}
  int GetChildrenCount();
  int removedSelf();
  int RemoveRecursivelyIfNoChildren();

  std::any value;  // the key of its parent
  // std::map<std::any, std::shared_ptr<PreplayResTrieNode>> children;
  std::any children;
  std::shared_ptr<AddrLocation> nodeType;
  std::shared_ptr<PreplayResTrieNode> detailChild;
  std::shared_ptr<PreplayResTrieNode> parent;
  bool isLeaf{false};
  bool isDetail{false};
  int leafRefCount{0};
  std::shared_ptr<PreplayResult> round;
  int rSeqIndex{0};
};

class PreplayResTrie {
 public:
  PreplayResTrie()
      : root(std::make_shared<PreplayResTrieNode>()),
        roundRefNodesHead(nullptr),
        roundRefNodesTail(nullptr) {}
  int64_t GetNodeCount();
  void TrackRoundNodes(
      std::vector<std::shared_ptr<PreplayResTrieNode>> refNodes,
      uint newNodeCount, std::shared_ptr<PreplayResult> round);
  std::vector<std::shared_ptr<PreplayResult>> GetActiveIRounds();
  int64_t GCRoundNodes();
  int64_t RemoveRoundNodes(std::shared_ptr<PreplayResTrieRoundNodes> rf);

  std::shared_ptr<PreplayResTrieNode> root;
  uint64_t lastestBN{0};
  uint64_t roundCount{0};
  std::map<uint64_t, bool> roundIds;
  std::shared_ptr<PreplayResTrieRoundNodes> roundRefNodesHead;
  std::shared_ptr<PreplayResTrieRoundNodes> roundRefNodesTail;
  uint roundRefCount{0};
  int64_t trieNodeCount{0};
};

class StateObject {
 public:
  evmc::address addr{};
  evmc::bytes32 hash{};
  Account address{};
  IntraBlockState db;
};

class rwRecorderImpl {
 public:
  rwRecorderImpl(IntraBlockState& db);
  void UpdateRHeader(ReuseTracerInfo field, std::any val);
  void UpdateRBlockhash(uint64_t num, evmc::bytes32 val);
  void UpdateRAccount(evmc::address addr, ReuseTracerInfo field, std::any val);
  void UpdateRStorage(evmc::address addr, ReuseTracerInfo field,
                      evmc::bytes32 key, evmc::bytes32 val);
  void UpdateWStorage(evmc::address addr, evmc::bytes32 key, evmc::bytes32 val);
  void UpdateWField(evmc::address addr, ReuseTracerInfo field, std::any val);
  void UpdateSuicide(evmc::address addr);
  IntraBlockState& statedb;
  std::map<evmc::address, std::shared_ptr<ReadState>> rState;
  std::shared_ptr<ReadChain> rChain;
  std::map<evmc::address, std::shared_ptr<WriteState>> wState;
  std::shared_ptr<ReadDetail> readDetail;
  std::map<evmc::address, std::shared_ptr<StateObject>> wObject;
  uint64_t wobjectCopy;
  uint64_t wobjectNotCopy;

 private:
};

struct RWMutex {
  std::mutex w;
  uint32_t writerSem{0};
  uint32_t readerSem{0};
  int32_t readCount{0};
  int32_t readerWait{0};
};

class TxPreplay : public std::enable_shared_from_this<TxPreplay> {
 public:
  TxPreplay(std::shared_ptr<ReuseTransaction> tx);
  void SetExternalTransferInfo(std::shared_ptr<RWRecord> rwrecord,
                               std::shared_ptr<ReuseTransaction> tx);
  std::shared_ptr<PreplayResult> CreateOrGerRound(uint64_t roundID,
                                                  bool& isNew);
  std::shared_ptr<PreplayResults> preplayResults;
  std::shared_ptr<evmc::bytes32> txHash;
  std::shared_ptr<intx::uint256> gasPrice;
  std::shared_ptr<uint64_t> gasLimit;
  std::shared_ptr<ReuseTransaction> tx;
  // std::chrono::steady_clock::time_point timestamp;
  std::shared_ptr<uint64_t> timestamp;
};

class PreplayResults {
 public:
  PreplayResults();
  lru_cache<uint64_t, std::shared_ptr<PreplayResult>> rounds;
  RWMutex roundsMu;
  std::shared_ptr<PreplayResTrie> mixTree;
  bool isTraceBaseMixTree{false};
  std::shared_ptr<SimpleTryLock> mixTreeMu;
  std::shared_ptr<TraceTrie> traceTrie;
  std::shared_ptr<SimpleTryLock> traceTrieMu;
  bool forcedTraceTrieGeneration{false};
  std::shared_ptr<PreplayResTrie> rWRecordTrie;
  bool isTraceBasedRWTrie{false};
  std::shared_ptr<SimpleTryLock> rWRecordTrieMu;
  bool isExternalTransfer{false};
  std::map<evmc::address, std::shared_ptr<intx::uint256>> deltaWrites;
  std::shared_ptr<TxPreplay> txPreplay;
};

struct MixStatus {
  HitSubType mixHitType{-1};
  std::vector<evmc::address> depHitAddr;
  std::map<evmc::address, std::any> depHitAddrMap;
  int depUnmatchedInHead{0};
  int unhitDepNodeCount{0};
  int detailCheckedCount{0};
  int writeDepCount{0};
  int writeDetailCount{0};
  int writeDetailTotal{0};
  uint64_t roundCount{0};
  uint64_t hitRoundID{0};
};

class ReuseStatus {
 public:
  ReuseStatus()
      : mixStatus(nullptr),
        traceStatus(nullptr),
        missNode(nullptr),
        blockNumber(nullptr) {}
  ReuseBaseStatus baseStatus;
  HitType hitType{-1};
  MissType missType{-1};
  std::shared_ptr<MixStatus> mixStatus;
  std::shared_ptr<TraceStatus> traceStatus;
  std::shared_ptr<PreplayResTrieNode> missNode;
  std::any missValue;
  int abortStorage{0};
  std::map<evmc::address, std::shared_ptr<TxResID>> traceTrieHitAddrs;
  evmc::bytes32 txHash;
  evmc::bytes32 blockHash;
  std::shared_ptr<intx::uint256> blockNumber;
  uint64_t gasUsed{0};
  bool tryPeekFailed{false};
  uint64_t roundCount{0};
};

enum AbortStorage : int {
  TxPreplayLock,
  TraceCheck,
  MixCheck,
  DeltaCheck,
  TrieCheck
};

struct WObjectWeakReference {
  WObjectWeakReference(evmc::bytes32 txHash, evmc::address address,
                       uint64_t timestamp, uint64_t roundID);
  evmc::bytes32 txHash;
  evmc::address address;
  uint64_t timestamp{0};
  uint64_t roundID{0};
};

bool IsExternalTransfer(std::shared_ptr<ReadDetail> readDetail,
                        std::shared_ptr<ReuseTransaction> tx);
std::any NewChildren(std::shared_ptr<AddrLocation> nodeType);
}  // namespace silkworm