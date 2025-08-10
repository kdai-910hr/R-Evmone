#include "tracerTypes.hpp"

#include <sys/types.h>
#include <time.h>
#include <unistd.h>

#include <chrono>
#include <cstdint>
#include <ethash/keccak.hpp>
#include <memory>
#include <ostream>
#include <thread>

#include "evmc/evmc.hpp"
#include "silkworm/cmpreuse/cmptypes/types.hpp"
#include "silkworm/cmpreuse/reuseTracer.hpp"
#include "silkworm/cmpreuse/reuseTracerTypes.hpp"
#include "silkworm/cmpreuse/traceTrie.hpp"
#include "silkworm/common/lru_cache.hpp"
#include "silkworm/common/util.hpp"
#include "silkworm/types/receipt.hpp"

namespace silkworm {
std::shared_ptr<TxResID> DEFAULT_TXRESID = std::make_shared<TxResID>();

void SimpleTryLock::Lock() {
  mtx.lock();
  locked = true;
}
void SimpleTryLock::Unlock() {
  locked = false;
  mtx.unlock();
}
bool SimpleTryLock::TryLock() { return locked; }
// GlobalCache
GlobalCache::GlobalCache()
    : preplayCacheTryLock(std::make_shared<SimpleTryLock>()),
      preplayCacheSize(100),
      preplayCache(lru_cache<evmc::bytes32, TxPreplay>(preplayCacheSize)),
      preplayRoundIDMu(std::make_shared<RWMutex>()) {}
std::shared_ptr<TxPreplay> GlobalCache::GetTxPreplay(evmc::bytes32 txHash) {
  preplayCacheTryLock->Lock();
  auto result = preplayCache.get(txHash);
  preplayCacheTryLock->Unlock();
  if (result)
    return std::make_shared<TxPreplay>(*result);
  else
    return nullptr;
}
uint64_t GlobalCache::NewRoundID() {
  preplayRoundIDMu->w.lock();
  if (preplayRoundID == UINT64_MAX)
    preplayRoundID = 1;
  else
    preplayRoundID++;
  preplayRoundIDMu->w.unlock();
  return preplayRoundID;
}
void GlobalCache::PauseForProcess() {
  std::this_thread::sleep_for(std::chrono::milliseconds(2));
}
std::shared_ptr<TxPreplay> GlobalCache::PeekTxPreplayInNonProcess(
    evmc::bytes32 txHash) {
  PauseForProcess();
  auto ret = doPeekTxPreplay(txHash);
  if (ret) ret->preplayResults->txPreplay = ret;
  return ret;
}
void GlobalCache::AddTxPreplay(std::shared_ptr<TxPreplay> txPreplay) {
  PauseForProcess();
  if (!txPreplay) return;
  preplayCacheTryLock->Lock();
  preplayCache.put(*(txPreplay->txHash), *txPreplay);
  preplayCacheTryLock->Unlock();
}
std::shared_ptr<TxPreplay> GlobalCache::doPeekTxPreplay(evmc::bytes32 txHash) {
  preplayCacheTryLock->Lock();
  auto result = preplayCache.peek(txHash);
  preplayCacheTryLock->Unlock();
  if (!result)
    return nullptr;
  else
    return std::make_shared<TxPreplay>(*result);
}
std::shared_ptr<PreplayResult> GlobalCache::SetMainResult(
    uint64_t roundID, std::shared_ptr<Receipt> receipt,
    std::shared_ptr<RWRecord> rwrecord,
    std::map<evmc::address, std::shared_ptr<TxResID>> accChanges,
    std::vector<std::shared_ptr<AddrLocValue>> readDeps,
    std::shared_ptr<TxPreplay> txPreplay) {
  if (!receipt || !rwrecord) {
    std::cout << "Error: [PreplayCache] nil error." << std::endl;
    return nullptr;
  }
  txPreplay->preplayResults->roundsMu.w.lock();
  auto isNew = false;
  auto round = txPreplay->CreateOrGerRound(roundID, isNew);
  assert(isNew);
  round->rWRecord = rwrecord;
  round->receipt = receipt;
  round->readDepSeq = readDeps;
  round->accChanges = accChanges;
  // skip wobj
  round->timestamp = std::chrono::steady_clock::now();
  if (!rwrecord->round) {
    round->filled = -1;
    rwrecord->round = round;
  } else
    round->filled = int64_t(rwrecord->round->roundID);
  txPreplay->preplayResults->roundsMu.w.unlock();
  return round;
}
// Cmpreuse
Cmpreuse::Cmpreuse() : mSRACache(std::make_shared<GlobalCache>()) {}
void Cmpreuse::PreplayTransaction(std::shared_ptr<Receipt> &receipt,
                                  IntraBlockState &statedb, BlockHeader header,
                                  uint64_t usedGas, uint64_t roundID,
                                  const evmc_message &msg,
                                  const ReuseTransaction &tx) {
  receipt = nullptr;
  std::shared_ptr<RWRecord> rwrecord;
  std::shared_ptr<STrace> trace;
  auto noOvermatching = false;  // CFG
  // uint64_t gas;
  // bool failed;
  auto reuseStatus = std::make_shared<ReuseStatus>();
  // auto reuseRound = std::make_shared<PreplayResult>();
  std::shared_ptr<PreplayResult> reuseRound = nullptr;
  std::vector<std::shared_ptr<AddrLocValue>> readDeps;
  reuseTransaction(reuseStatus, reuseRound, statedb, header, msg.recipient,
                   true);
  if (reuseStatus->baseStatus == Hit) {
    std::cout << "HIT!!!!" << std::endl;
    assert(reuseStatus->hitType != DeltaHit);
    assert(!(reuseStatus->hitType == MixHit &&
             (reuseStatus->mixStatus->mixHitType == AllDeltaHit ||
              reuseStatus->mixStatus->mixHitType == PartialDeltaHit)));
    auto isAllDepHit = (reuseStatus->hitType == MixHit &&
                        reuseStatus->mixStatus->mixHitType == AllDepHit) ||
                       (reuseStatus->hitType == TraceHit &&
                        reuseStatus->traceStatus->traceHitType == AllDepHit);
    std::cout << HitTypeToString(reuseStatus->hitType) << " "
              << HitSubTypeToString(reuseStatus->traceStatus->traceHitType)
              << std::endl;
    if (!noOvermatching) {
      if (reuseStatus->hitType == MixHit &&
          reuseStatus->mixStatus->mixHitType == PartialHit) {
        // pass
      } else if (reuseStatus->hitType == MixHit &&
                 reuseStatus->mixStatus->mixHitType == AllDepHit) {
        // pass
      } else if (reuseStatus->hitType == TraceHit) {
        if (reuseStatus->traceTrieHitAddrs.size()) {
          for (auto it : reuseStatus->traceTrieHitAddrs) {
            if (!it.second) {
              statedb.UpdateAccountChanged(it.first, DEFAULT_TXRESID);
            } else {
              statedb.UpdateAccountChanged(it.first, it.second);
            }
          }
          statedb.UpdateAccountChanged(header.beneficiary, DEFAULT_TXRESID);
        } else {
          std::cout << "Error: Can not find the traceTrieHitAddrs."
                    << std::endl;
        }
      } else {
        // pass;
      }
    }
    // receipt =
    if (reuseStatus->hitType == TraceHit &&
        reuseStatus->traceStatus->traceHitType == OpHit) {
      auto hitTrace = reuseRound->trace;
      auto registers = reuseStatus->traceStatus->searchResult->registers;
      rwrecord = hitTrace->GenerateRWRecord(statedb, registers);
      auto wState = rwrecord->wState;
      std::cout << "wState size: " << wState.size() << std::endl;
      if (wState.size()) {
        auto storage__ = wState.begin()->second->dirtyStorage;
        std::cout << "dirtyStorage size: " << storage__.size() << std::endl;
        for (auto it : storage__) {
          std::cout << "Address: " << to_hex(it.first)
                    << "\nValue: " << to_hex(it.second) << "\n"
                    << std::endl;
        }
      }
    }
    // trace = reuseRound->trace;
  } else
    std::cout << "why not hit? " << std::endl;
  // If not hit, do nothing.
  //
  return;
}
std::shared_ptr<Receipt> Cmpreuse::TryCreateReicpt(
    IntraBlockState &statedb, BlockHeader header,
    std::shared_ptr<ReuseTransaction> tx, evmc_message msg) {
  return nullptr;
}
void Cmpreuse::reuseTransaction(std::shared_ptr<ReuseStatus> status,
                                std::shared_ptr<PreplayResult> &round,
                                IntraBlockState &statedb, BlockHeader header,
                                evmc::address to, bool NoOverMatching) {
  std::shared_ptr<TraceTrieSearchResult> sr;
  status->baseStatus = Undefined;
  auto roundCount = uint64_t(0);
  std::shared_ptr<TxPreplay> txPreplay =
      mSRACache->GetTxPreplay(statedb.get_code_hash(to));
  if (!txPreplay) {
    status->baseStatus = NoPreplay;
    std::cout << "NoPreplay" << std::endl;
    return;
  }
  // cfg
  auto singleFuture = false;
  auto noTrace = false;
  auto addFastPath = false;
  auto traceIsOff = singleFuture || noTrace;
  if (traceIsOff || addFastPath) {
    if (NoOverMatching) {
      tryTrieCheck(round, roundCount, txPreplay, statedb, header, status);
      if (status->baseStatus == Unknown) {
        status->roundCount = roundCount;
        return;
      }
    } else {
      tryMixCheck(round, roundCount, txPreplay, statedb, header, status);
      if (status->baseStatus == Miss || status->baseStatus == Unknown) return;
    }
  }

  if (!traceIsOff) {
    if (status->baseStatus == Undefined) {
      tryTraceCheck(sr, round, txPreplay, statedb, header, status);
      if (status->baseStatus == Miss || status->baseStatus == Unknown) {
        std::cout << "DEBUG: 1" << std::endl;
        status->roundCount = roundCount;
        return;
      }
    }
    if (!addFastPath) {
      if (status->baseStatus == Undefined) {
        tryTrieCheck(round, roundCount, txPreplay, statedb, header, status);
        if (status->baseStatus == Unknown) {
          std::cout << "DEBUG: 2" << std::endl;
          status->roundCount = roundCount;
          return;
        }
      }
    }
  }

  if (status->baseStatus != Hit) {
    std::cout << "Error: Should be hit." << std::endl;
    exit(-1);
  }
  status->missNode = nullptr;
  setStatedb(statedb, header, txPreplay, round, status, sr);
}
void Cmpreuse::tryTrieCheck(std::shared_ptr<PreplayResult> &round,
                            uint64_t &roundCount,
                            std::shared_ptr<TxPreplay> txPreplay,
                            IntraBlockState &statedb, BlockHeader header,
                            std::shared_ptr<ReuseStatus> status) {
  txPreplay->preplayResults->rWRecordTrieMu->Lock();
  trieCheck(round, roundCount, txPreplay, statedb, header);
  txPreplay->preplayResults->rWRecordTrieMu->Unlock();
  if (round) {
    status->baseStatus = Hit;
    status->hitType = TrieHit;
    MixStatus mixStatus;
    mixStatus.mixHitType = NotMixHit;
    mixStatus.unhitDepNodeCount = -1;
    mixStatus.detailCheckedCount =
        round->rWRecord->readDetail->readDetailSeq.size();
    mixStatus.roundCount = roundCount;
    status->mixStatus = std::make_shared<MixStatus>(mixStatus);
  }
  return;
}
void Cmpreuse::trieCheck(std::shared_ptr<PreplayResult> &res,
                         uint64_t &roundCount,
                         std::shared_ptr<TxPreplay> txPreplay,
                         IntraBlockState &statedb, BlockHeader header) {
  auto trie = txPreplay->preplayResults->rWRecordTrie;
  auto trieNode = SearchTree(trie, statedb, header);
  if (trieNode)
    res = trieNode->round;
  else
    res = nullptr;
  roundCount = trie->roundCount;
}
void Cmpreuse::tryMixCheck(std::shared_ptr<PreplayResult> &round,
                           uint64_t &roundCount,
                           std::shared_ptr<TxPreplay> txPreplay,
                           IntraBlockState &statedb, BlockHeader header,
                           std::shared_ptr<ReuseStatus> status) {
  txPreplay->preplayResults->mixTreeMu->Lock();
  std::shared_ptr<PreplayResTrieNode> missNode = nullptr;
  std::any missValue;
  std::shared_ptr<MixStatus> mixStatus = nullptr;
  mixCheck(round, mixStatus, txPreplay, statedb, header);
  txPreplay->preplayResults->mixTreeMu->Unlock();
  status->mixStatus = mixStatus;
  if (round) {
    status->baseStatus = Hit;
    status->hitType = MixHit;
    status->mixStatus->hitRoundID = round->roundID;
  } else {
    status->baseStatus = Unknown;
    status->abortStorage = MixCheck;
  }
  return;
}
void Cmpreuse::mixCheck(std::shared_ptr<PreplayResult> &round,
                        std::shared_ptr<MixStatus> mixStatus,
                        std::shared_ptr<TxPreplay> txPreplay,
                        IntraBlockState &statedb, BlockHeader header) {
  auto trie = txPreplay->preplayResults->mixTree;
  SearchMixTree(round, mixStatus, trie, statedb, header);
  if (round) {
    if (!CheckRChain(round->rWRecord, header)) {
      std::cout << "Error: Depcheck unmatch due to chain info." << std::endl;
      exit(-1);
    }
    auto noDeltacheck = mixStatus->mixHitType != AllDeltaHit &&
                        mixStatus->mixHitType != PartialDeltaHit;
    if (!CheckRState(round->rWRecord, statedb, noDeltacheck)) {
      std::cout << "Error: Depcheck unmatch due to state info." << std::endl;
      exit(-1);
    }
    if (mixStatus->mixHitType == PartialHit) {
      auto headUmatched = 0;
      for (auto alv : round->readDepSeq) {
        if (alv->addLoc->address == mixStatus->depHitAddr[0])
          break;
        else if (alv->addLoc->field == Dependence)
          headUmatched++;
      }
      mixStatus->depUnmatchedInHead = headUmatched;
    }
  }
}
void Cmpreuse::tryTraceCheck(std::shared_ptr<TraceTrieSearchResult> &sr,
                             std::shared_ptr<PreplayResult> &round,
                             std::shared_ptr<TxPreplay> txPreplay,
                             IntraBlockState &statedb, BlockHeader header,
                             std::shared_ptr<ReuseStatus> status) {
  txPreplay->preplayResults->traceTrieMu->Lock();
  sr = traceCheck(txPreplay, statedb, header);
  txPreplay->preplayResults->traceTrieMu->Unlock();
  std::cout << "sr is null ? " << (sr == nullptr) << std::endl;

  if (sr) {
    status->traceStatus = sr->traceStatus;
    // std::cout << HitTypeToString(status->hitType) << ", "
    //           << HitSubTypeToString(status->traceStatus->traceHitType)
    //           << std::endl;
    if (sr->hit) {
      status->baseStatus = Hit;
      status->hitType = TraceHit;
      round = sr->round;
    } else {
      status->baseStatus = Miss;
      status->missType = TraceMiss;
    }
  }
  return;
}
std::shared_ptr<TraceTrieSearchResult> Cmpreuse::traceCheck(
    std::shared_ptr<TxPreplay> txPreplay, IntraBlockState &statedb,
    BlockHeader header) {
  std::shared_ptr<TraceTrie> trie;
  auto t = txPreplay->preplayResults->traceTrie;
  if (t) trie = t;
  if (trie)
    return trie->SearchTraceTrie(statedb, header, mSRACache);
  else
    return nullptr;
}
void Cmpreuse::setStatedb(IntraBlockState &statedb, BlockHeader header,
                          std::shared_ptr<TxPreplay> txPreplay,
                          std::shared_ptr<PreplayResult> round,
                          std::shared_ptr<ReuseStatus> status,
                          std::shared_ptr<TraceTrieSearchResult> sr) {
  if (status->baseStatus != Hit) {
    std::cout << "Error: Wrong call." << std::endl;
    exit(-1);
  }
  // Incomplete
  switch (status->hitType) {
    case DeltaHit:  // pass
      break;
    case TrieHit:
      ApplyWStates(statedb, round->rWRecord, status->mixStatus);
      break;
    case MixHit:
      std::cout << "Encounter MixHit!" << std::endl;
      MixApplyObjState(statedb, round->rWRecord, round->wObjectWeakRefs,
                       txPreplay, status->mixStatus);
      break;
    case TraceHit: {
      std::cout << "Encounter TraceHit!" << std::endl;
      auto txResMap = sr->_ApplyStores(txPreplay, status->traceStatus, false);
      status->traceTrieHitAddrs = txResMap;
      break;
    }
    default:
      std::cout << "Error: There is a unexpected hit type." << std::endl;
      exit(-1);
  }
}
void Cmpreuse::setRWRecordTrie(std::shared_ptr<TxPreplay> txPreplay,
                               std::shared_ptr<PreplayResult> &round) {
  auto trie = txPreplay->preplayResults->rWRecordTrie;
  InsertRecord(trie, round);
}
std::shared_ptr<TxPreplay> Cmpreuse::addNewTx(
    std::shared_ptr<ReuseTransaction> tx, std::shared_ptr<RWRecord> rwrecord) {
  auto txPreplay = std::make_shared<TxPreplay>(tx);
  txPreplay->SetExternalTransferInfo(rwrecord, tx);
  mSRACache->AddTxPreplay(txPreplay);
  return txPreplay;
}
void Cmpreuse::setAllResults(
    std::shared_ptr<ReuseStatus> reuseStatus, uint64_t curRoundID,
    std::shared_ptr<ReuseTransaction> tx, std::shared_ptr<Receipt> receipt,
    std::shared_ptr<RWRecord> rwrecord,
    std::map<evmc::address, std::shared_ptr<TxResID>> accChanges,
    std::vector<std::shared_ptr<AddrLocValue>> readDep,
    std::shared_ptr<STrace> trace) {
  if (!receipt || !rwrecord) {
    std::cout << "Error: Cmpreuse receipt or rwrecord should not be null."
              << std::endl;
    exit(-1);
  }
  auto txHash = *(tx->txHash);
  auto txPreplay = mSRACache->PeekTxPreplayInNonProcess(txHash);
  auto setDelta = false;
  if (!txPreplay) {
    txPreplay = addNewTx(tx, rwrecord);
  }
  auto start = std::chrono::steady_clock::now();
  auto round = mSRACache->SetMainResult(curRoundID, receipt, rwrecord,
                                        accChanges, readDep, txPreplay);
  // skip addAccountSnapshot
  if (round) round->trace = trace;
  auto notHit = reuseStatus->baseStatus != Hit;
  // if (notHit)
  mSRACache->PauseForProcess();
  // To be changed as cfg
  auto traceNeeded = true;
  auto addFastPath = true;
  auto noOvermatching = true;
  auto singleFuture = true;
  // To be changed as cfg
  auto mixTreeNeeded = (!traceNeeded && addFastPath) && !noOvermatching;
  auto newMixRecord =
      notHit || !(reuseStatus->hitType == MixHit &&
                  reuseStatus->mixStatus->mixHitType == AllDepHit);
  if (mixTreeNeeded && newMixRecord) {
    txPreplay->preplayResults->mixTreeMu->Lock();
    if (!trace && txPreplay->preplayResults->isTraceBaseMixTree) {
    } else {
      if (!trace && !txPreplay->preplayResults->isTraceBaseMixTree) {
        if (txPreplay->preplayResults->mixTree->roundCount != 0)
          txPreplay->preplayResults->mixTree =
              std::make_shared<PreplayResTrie>();
        txPreplay->preplayResults->isTraceBaseMixTree = true;
      }
      if (!singleFuture || txPreplay->preplayResults->mixTree->roundCount == 0)
        setMixTree(tx, txPreplay, round, false);
    }
    txPreplay->preplayResults->mixTreeMu->Unlock();
  }
  auto rwTreeNeededBeforeTrace =
      (!traceNeeded || addFastPath) && noOvermatching;
  auto rwTreeNeededAfterTrace = traceNeeded && !addFastPath;
  auto rwTreeNeeded = rwTreeNeededBeforeTrace || rwTreeNeededAfterTrace;
  auto newRWRecord =
      notHit || (rwTreeNeededBeforeTrace && reuseStatus->hitType != TrieHit);
  if (rwTreeNeeded && newRWRecord) {
    auto curBlockNumber = (*(reuseStatus->blockNumber))[0];
    txPreplay->preplayResults->rWRecordTrieMu->Lock();
    if (!trace && txPreplay->preplayResults->isTraceBasedRWTrie) {
    } else {
      if (trace && !txPreplay->preplayResults->isTraceBasedRWTrie) {
        if (txPreplay->preplayResults->rWRecordTrie->roundCount) {
          txPreplay->preplayResults->rWRecordTrie =
              std::make_shared<PreplayResTrie>();
        }
        txPreplay->preplayResults->isTraceBasedRWTrie = true;
      }
      if (!singleFuture ||
          txPreplay->preplayResults->rWRecordTrie->roundCount == 0) {
        setRWRecordTrie(txPreplay, round);
      }
    }
    txPreplay->preplayResults->rWRecordTrieMu->Unlock();
  }
  mSRACache->PauseForProcess();
  auto newTraceRecord = false;
  if (notHit)
    newTraceRecord = true;
  else {
    if (reuseStatus->hitType == TraceHit) {
      if (noOvermatching) {
        if (reuseStatus->traceStatus->traceHitType == OpHit) {
          newTraceRecord = true;
        }
      } else {
        if (!(reuseStatus->traceStatus->traceHitType == AllDepHit)) {
          newTraceRecord = true;
        }
      }
    }
  }
  if (traceNeeded && newTraceRecord && trace) {
    txPreplay->preplayResults->traceTrieMu->Lock();
    setTraceTrie(tx, txPreplay, round, trace, reuseStatus);
    txPreplay->preplayResults->traceTrieMu->Unlock();
  }
  return;
}
void Cmpreuse::setMixTree(std::shared_ptr<ReuseTransaction> tx,
                          std::shared_ptr<TxPreplay> txPreplay,
                          std::shared_ptr<PreplayResult> round, bool setDelta) {
  InsertMixTree(tx, txPreplay->preplayResults->mixTree, round, setDelta);
}
void Cmpreuse::setTraceTrie(std::shared_ptr<ReuseTransaction> tx,
                            std::shared_ptr<TxPreplay> txPreplay,
                            std::shared_ptr<PreplayResult> round,
                            std::shared_ptr<STrace> trace,
                            std::shared_ptr<ReuseStatus> reuseStatus) {
  std::shared_ptr<TraceTrie> traceTrie;
  if (txPreplay->preplayResults->traceTrie) {
    traceTrie = txPreplay->preplayResults->traceTrie;
  } else {
    traceTrie = std::make_shared<TraceTrie>(tx);
    txPreplay->preplayResults->traceTrie = traceTrie;
  }
  std::shared_ptr<TraceTrieSearchResult> result;
  if (reuseStatus->baseStatus == Hit && reuseStatus->hitType == TraceHit) {
    result = reuseStatus->traceStatus->searchResult;
  }
  traceTrie->InsertTrace(trace, round, result, reuseStatus);
}
//
std::shared_ptr<PreplayResTrieNode> SearchTree(
    std::shared_ptr<PreplayResTrie> trie, IntraBlockState &statedb,
    BlockHeader header) {
  auto cur = trie->root;
  if (cur->nodeType == nullptr) {
    return nullptr;
  }
  while (!cur->isLeaf) {
    auto child = getChild(cur, statedb, header);

    if (child) {
      cur = child;
    } else
      return nullptr;
  }
  return cur;
}
std::shared_ptr<PreplayResTrieNode> getChild(
    std::shared_ptr<PreplayResTrieNode> cur, IntraBlockState &statedb,
    BlockHeader header) {
  auto addr = cur->nodeType->address;
  switch (cur->nodeType->field) {
    case Coinbase: {
      auto map_ = std::any_cast<
          std::map<evmc::address, std::shared_ptr<PreplayResTrieNode>>>(
          cur->children);
      if (map_.count(header.beneficiary))
        return map_[header.beneficiary];
      else
        return nullptr;
    }
    case Timestamp: {
      auto map_ = std::any_cast<
          std::map<uint64_t, std::shared_ptr<PreplayResTrieNode>>>(
          cur->children);
      if (map_.count(header.timestamp))
        return map_[header.timestamp];
      else
        return nullptr;
    }
    case Number: {
      auto map_ = std::any_cast<
          std::map<uint64_t, std::shared_ptr<PreplayResTrieNode>>>(
          cur->children);
      if (map_.count(header.number))
        return map_[header.number];
      else
        return nullptr;
    }
    case Difficulty: {
      auto map_ = std::any_cast<
          std::map<uint64_t, std::shared_ptr<PreplayResTrieNode>>>(
          cur->children);
      if (map_.count(header.difficulty[0]))
        return map_[header.difficulty[0]];
      else
        return nullptr;
    }
    case GasLimit: {
      auto map_ = std::any_cast<
          std::map<uint64_t, std::shared_ptr<PreplayResTrieNode>>>(
          cur->children);
      if (map_.count(header.gas_limit))
        return map_[header.gas_limit];
      else
        return nullptr;
    }
    case Blockhash: {
      auto value = evmc::bytes32{};
      auto map_ = std::any_cast<
          std::map<evmc::bytes32, std::shared_ptr<PreplayResTrieNode>>>(
          cur->children);
      if (map_.count(value))
        return map_[value];
      else
        return nullptr;
    }
    case Exist: {
      auto value = statedb.exists(addr);
      auto map_ =
          std::any_cast<std::map<bool, std::shared_ptr<PreplayResTrieNode>>>(
              cur->children);
      if (map_.count(value))
        return map_[value];
      else
        return nullptr;
    }
    case Empty: {
      auto value = statedb.is_dead(addr);
      auto map_ =
          std::any_cast<std::map<bool, std::shared_ptr<PreplayResTrieNode>>>(
              cur->children);
      if (map_.count(value))
        return map_[value];
      else
        return nullptr;
    }
    case Balance: {
      auto value = intx::be::store<evmc::bytes32>(statedb.get_balance(addr));
      auto map_ = std::any_cast<
          std::map<evmc::bytes32, std::shared_ptr<PreplayResTrieNode>>>(
          cur->children);
      if (map_.count(value))
        return map_[value];
      else
        return nullptr;
    }
    case Nonce: {
      auto value = statedb.get_nonce(addr);
      auto map_ = std::any_cast<
          std::map<uint64_t, std::shared_ptr<PreplayResTrieNode>>>(
          cur->children);
      if (map_.count(value))
        return map_[value];
      else
        return nullptr;
    }
    case CodeHash: {
      auto value = statedb.get_code_hash(addr);
      auto map_ = std::any_cast<
          std::map<evmc::bytes32, std::shared_ptr<PreplayResTrieNode>>>(
          cur->children);
      if (map_.count(value))
        return map_[value];
      else
        return nullptr;
    }
    case Storage: {  // ZYFDEBUG
      auto position = std::any_cast<evmc::bytes32>(cur->nodeType->loc);
      auto value = statedb.get_current_storage(addr, position);
      auto map_ = std::any_cast<
          std::map<evmc::bytes32, std::shared_ptr<PreplayResTrieNode>>>(
          cur->children);
      if (map_.count(value))
        return map_[value];
      else
        return nullptr;
    }
    case CommittedStorage: {
      auto position = std::any_cast<evmc::bytes32>(cur->nodeType->loc);
      auto value = statedb.get_original_storage(addr, position);
      auto map_ = std::any_cast<
          std::map<evmc::bytes32, std::shared_ptr<PreplayResTrieNode>>>(
          cur->children);
      if (map_.count(value))
        return map_[value];
      else
        return nullptr;
    }
    case Dependence: {
      auto value = to_hex(statedb.get_code_hash(addr));
      auto map_ = std::any_cast<
          std::map<std::string, std::shared_ptr<PreplayResTrieNode>>>(
          cur->children);
      if (map_.count(value))
        return map_[value];
      else
        return nullptr;
    }
    case MinBalance: {
      auto value = statedb.get_balance(addr) >=
                   std::any_cast<intx::uint256>(cur->nodeType->loc);
      auto map_ =
          std::any_cast<std::map<bool, std::shared_ptr<PreplayResTrieNode>>>(
              cur->children);
      if (map_.count(value))
        return map_[value];
      else
        return nullptr;
    }
    default:
      std::cout << "Error: Wrong field " << cur->nodeType->field << std::endl;
      exit(-1);
  }
  return nullptr;
}
void SearchMixTree(std::shared_ptr<PreplayResult> &round,
                   std::shared_ptr<MixStatus> mixStatus,
                   std::shared_ptr<PreplayResTrie> trie,
                   IntraBlockState &statedb, BlockHeader header) {
  auto cur = trie->root;
  if (!cur->nodeType) {
    round = nullptr;
    return;
  }
  std::vector<evmc::address> matchedDeps;
  std::map<evmc::address, std::any> depMatchedMap;
  auto allDepMatched = true;
  auto allDetailMatched = true;
  auto checkedDepCount = 0;
  auto checkedNodeCount = 0;
  while (!cur->isLeaf) {
    auto nodeType_ = cur->nodeType;
    auto child = getChild(cur, statedb, header);
    checkedNodeCount++;
    if (nodeType_->field == Dependence) checkedDepCount++;
    if (child) {
      cur = child;
      if (nodeType_->field == Dependence) {
        allDetailMatched = false;
        matchedDeps.push_back(nodeType_->address);
        depMatchedMap[nodeType_->address] = true;
      }
    } else {
      if (cur->detailChild) {
        allDepMatched = false;
        cur = cur->detailChild;
      } else {
        mixStatus->mixHitType = NotMixHit;
        mixStatus->depHitAddr = matchedDeps;
        mixStatus->depHitAddrMap = depMatchedMap;
        mixStatus->unhitDepNodeCount = checkedDepCount - matchedDeps.size();
        mixStatus->detailCheckedCount = checkedNodeCount - checkedDepCount;
        return;
      }
    }
  }
  auto mixHitType = PartialHit;
  if (allDepMatched)
    mixHitType = AllDepHit;
  else if (allDetailMatched)
    mixHitType = AllDetailHit;
  round = cur->round;
  mixStatus->mixHitType = mixHitType;
  mixStatus->depHitAddr = matchedDeps;
  mixStatus->depHitAddrMap = depMatchedMap;
  mixStatus->unhitDepNodeCount = checkedDepCount - matchedDeps.size();
  mixStatus->detailCheckedCount = checkedNodeCount - checkedDepCount;
}
bool CheckRChain(std::shared_ptr<RWRecord> rw, BlockHeader header) {
  if (rw->rChain->coinbase && header.beneficiary != *(rw->rChain->coinbase))
    return false;
  if (rw->rChain->timestamp && header.timestamp != *(rw->rChain->timestamp))
    return false;
  if (rw->rChain->number && header.number != (*(rw->rChain->number))[0])
    return false;
  if (rw->rChain->difficulty && header.difficulty != *(rw->rChain->difficulty))
    return false;
  if (rw->rChain->gasLimit && header.gas_limit != *(rw->rChain->gasLimit))
    return false;
  if (rw->rChain->blockHash.size()) {  // pass
  }
  return true;
}
bool CheckRState(std::shared_ptr<RWRecord> rw, IntraBlockState &statedb,
                 bool noDeltaCheck) {
  for (auto it : rw->rState) {
    if (noDeltaCheck) {
      if (it.second->exist && statedb.exists(it.first) != *(it.second->exist)) {
        return false;
      }
      if (it.second->empty &&
          statedb.is_dead(it.first) != *(it.second->empty)) {
        return false;
      }
      if (it.second->balance &&
          statedb.get_balance(it.first) != *(it.second->balance)) {
        return false;
      }
      if (it.second->nonce &&
          statedb.get_nonce(it.first) != *(it.second->nonce)) {
        return false;
      }
    }
    if (it.second->codeHash &&
        statedb.get_code_hash(it.first) != *(it.second->codeHash)) {
      return false;
    }
    if (it.second->storage.size()) {
      for (auto it2 : it.second->storage) {
        if (statedb.get_current_storage(it.first, it2.first) != it2.second) {
          return false;
        }
      }
    }
    if (it.second->committedStorage.size()) {
      for (auto it2 : it.second->committedStorage) {
        if (statedb.get_original_storage(it.first, it2.first) != it2.second) {
          return false;
        }
      }
    }
  }
  return true;
}
bool ApplyWState(IntraBlockState &statedb, evmc::address addr,
                 std::shared_ptr<WriteState> ws) {
  if (ws->nonce) statedb.set_nonce(addr, *(ws->nonce));
  if (ws->balance) statedb.set_balance(addr, *(ws->balance));
  if (ws->code) statedb.set_code(addr, ByteView(*(ws->code)));
  if (ws->dirtyStorage.size()) {
    for (auto it : ws->dirtyStorage) {
      statedb.set_storage(addr, it.first, it.second);
    }
  }
  return ws->suicided && *(ws->suicided);
}
void ApplyWStates(IntraBlockState &statedb, std::shared_ptr<RWRecord> rw,
                  std::shared_ptr<MixStatus> mixStatus) {
  std::vector<evmc::address> suicideAddr;
  auto wroteDetailCount = 0;
  for (auto it : rw->wState) {
    if (ApplyWState(statedb, it.first, it.second))
      suicideAddr.push_back(it.first);
    wroteDetailCount += it.second->itemCount;
  }
  for (auto addr : suicideAddr) {
    statedb.record_suicide(addr);
  }
  if (mixStatus) {
    mixStatus->writeDetailCount = wroteDetailCount;
    mixStatus->writeDetailTotal = wroteDetailCount;
  }
}
void MixApplyObjState(
    IntraBlockState &statedb, std::shared_ptr<RWRecord> rw,
    std::map<evmc::address, std::shared_ptr<WObjectWeakReference>> wobjRefs,
    std::shared_ptr<TxPreplay> txPreplay,
    std::shared_ptr<MixStatus> mixStatus) {
  std::vector<evmc::address> suicideAddr;
  auto WDeltas = txPreplay->preplayResults->deltaWrites;
  int wroteObjCount = 0, wroteDetailCount = 0, writeDetailTotal = 0;
  for (auto it : rw->wState) {
    auto addressWrote = false;
    if (mixStatus->depHitAddrMap.count(it.first)) {
      /*func (wrm WObjectWeakRefMap) GetMatchedRef(addr common.Address,
    txPreplay *TxPreplay) (*WObjectWeakReference, bool) { if ref, rok :=
    wrm[addr]; rok && ref.Timestamp == txPreplay.Timestamp { return ref, rok
      }
      return nil, false
    }*/
      if (wobjRefs.count(it.first) &&
          wobjRefs[it.first]->timestamp == *(txPreplay->timestamp)) {
      }
    } else {
    }
    if (!addressWrote) {
      if (ApplyWState(statedb, it.first, it.second))
        suicideAddr.push_back(it.first);
      wroteDetailCount += it.second->itemCount;
    }
    writeDetailTotal += it.second->itemCount;
  }
  for (auto addr : suicideAddr) statedb.record_suicide(addr);
  mixStatus->writeDetailCount = wroteDetailCount;
  mixStatus->writeDetailTotal = writeDetailTotal;
  // mixStatus->writeDepCount = wroteObjCount;
}
void InsertMixTree(std::shared_ptr<ReuseTransaction> tx,
                   std::shared_ptr<PreplayResTrie> trie,
                   std::shared_ptr<PreplayResult> round,
                   bool IsExternalTransfer) {
  auto leaves = std::vector<std::shared_ptr<PreplayResTrieNode>>();
  auto newNodeCount = std::make_shared<uint>(0);
  auto cur = trie->root;
  std::map<ReuseTracerInfo, bool> fieldHitDep;
  std::map<evmc::address, bool> addrHitDep;
  std::map<evmc::address, bool> depCheckedAddr;
  auto checkedButNotHit = 0;
  insertDep2MixTree(cur, 0, 0, fieldHitDep, addrHitDep, depCheckedAddr,
                    checkedButNotHit, leaves, newNodeCount, round, tx,
                    IsExternalTransfer);
  trie->roundCount++;
  trie->TrackRoundNodes(leaves, *newNodeCount, round);
  return;
}
void insertDep2MixTree(std::shared_ptr<PreplayResTrieNode> cur,
                       int readDepIndex, int detailDepIndex,
                       std::map<ReuseTracerInfo, bool> &fieldHitDep,
                       std::map<evmc::address, bool> &addrHitDep,
                       std::map<evmc::address, bool> &depCheckedAddr, int noHit,
                       std::vector<std::shared_ptr<PreplayResTrieNode>> &leaves,
                       std::shared_ptr<uint> newNodeCount,
                       std::shared_ptr<PreplayResult> round,
                       std::shared_ptr<ReuseTransaction> tx,
                       bool isExternalTransfer) {
  auto readDepSeq = round->readDepSeq;
  auto detailSeq = round->rWRecord->readDetail->readDetailSeq;
  if (readDepIndex >= (int)readDepSeq.size()) {
    for (auto i = detailDepIndex; i < (int)detailSeq.size(); i++) {
      if (detailSeq[i]->addLoc->field < Balance ||
          addrHitDep[detailSeq[i]->addLoc->address])
        continue;
      auto isNew = false;
      cur = insertNode(cur, detailSeq[i], detailDepIndex + i, isNew);
      if (isNew) (*newNodeCount)++;
      isNew = false;
    }
    if (cur->isLeaf)
      cur->leafRefCount++;
    else {
      cur->isLeaf = true;
      cur->round = round;
      cur->leafRefCount = 1;
    }
    leaves.push_back(cur);
    return;
  }
  auto curDep = readDepSeq[readDepIndex];
  auto curAddr = curDep->addLoc->address;
  auto child = cur;
  if (curDep->addLoc->field < Balance) {
    if (fieldHitDep[curDep->addLoc->field])
      insertDep2MixTree(cur, readDepIndex + 1, detailDepIndex, fieldHitDep,
                        addrHitDep, depCheckedAddr, noHit, leaves, newNodeCount,
                        round, tx, isExternalTransfer);
    else {
      fieldHitDep[curDep->addLoc->field] = true;
      std::cout << "Error: insertDep2MixTree may not insert chainfield."
                << std::endl;
      exit(-1);
    }
  } else {
    addrHitDep[curAddr] = true;
    depCheckedAddr[curAddr] = true;
    auto isNew = false;
    child = insertNode(cur, curDep, -1, isNew);
    if (isNew) (*newNodeCount)++;
    insertDetail2MixTree(cur, readDepIndex + 1, detailDepIndex, fieldHitDep,
                         addrHitDep, depCheckedAddr, noHit, leaves,
                         newNodeCount, round, tx, isExternalTransfer);
    addrHitDep[curAddr] = false;
    if (!cur->detailChild) {
      cur->detailChild = std::make_shared<PreplayResTrieNode>();
      cur->detailChild->parent = cur;
      (*newNodeCount)++;
    }
    insertDetail2MixTree(cur->detailChild, readDepIndex + 1, detailDepIndex,
                         fieldHitDep, addrHitDep, depCheckedAddr, noHit + 1,
                         leaves, newNodeCount, round, tx, isExternalTransfer);
    depCheckedAddr[curAddr] = false;
  }
  return;
}
void insertDetail2MixTree(
    std::shared_ptr<PreplayResTrieNode> cur, int readDepIndex,
    int detailDepIndex, std::map<ReuseTracerInfo, bool> &fieldHitDep,
    std::map<evmc::address, bool> &addrHitDep,
    std::map<evmc::address, bool> &depCheckedAddr, int noHit,
    std::vector<std::shared_ptr<PreplayResTrieNode>> &leaves,
    std::shared_ptr<uint> newNodeCount, std::shared_ptr<PreplayResult> round,
    std::shared_ptr<ReuseTransaction> tx, bool isExternalTransfer) {
  auto readDepSeq = round->readDepSeq;
  auto detailSeq = round->rWRecord->readDetail->readDetailSeq;
  if (detailDepIndex >= int(detailSeq.size())) {
    if (cur->isLeaf)
      cur->leafRefCount++;
    else {
      cur->isLeaf = true;
      cur->round = round;
      cur->leafRefCount = 1;
    }
    leaves.push_back(cur);
    return;
  }
  auto detailRead = detailSeq[detailDepIndex];
  if (detailRead->addLoc->field < Balance) {
    if (!fieldHitDep[detailRead->addLoc->field]) {
      if (detailRead->addLoc->field != Number &&
          detailRead->addLoc->field != Blockhash) {
        readDepIndex++;
      }
      fieldHitDep[detailRead->addLoc->field] = true;
      auto isNew = false;
      cur = insertNode(cur, detailRead, detailDepIndex, isNew);
      if (isNew) (*newNodeCount)++;
    }
    insertDetail2MixTree(cur, readDepIndex, detailDepIndex + 1, fieldHitDep,
                         addrHitDep, depCheckedAddr, noHit, leaves,
                         newNodeCount, round, tx, isExternalTransfer);
    fieldHitDep[detailRead->addLoc->field] = false;
    return;
  } else {
    auto detailReadAddr = detailRead->addLoc->address;
    auto isNewAddr = !depCheckedAddr[detailReadAddr];
    if (isNewAddr && noHit < 4 &&
        !(noHit > 0 && noHit <= 4 && readDepIndex > 7)) {
      insertDep2MixTree(cur, readDepIndex, detailDepIndex, fieldHitDep,
                        addrHitDep, depCheckedAddr, noHit, leaves, newNodeCount,
                        round, tx, isExternalTransfer);

    } else {
      if (!addrHitDep[detailReadAddr]) {
        auto isNew = false;
        if (isExternalTransfer) {
          if (detailRead->addLoc->field == Balance) {
            assert(detailDepIndex == 1 || detailDepIndex == 3);
            auto isSender = detailDepIndex == 1;
            if (isSender) {
              auto minB = *(tx->value) + *(tx->gas) * *(tx->gasPrice);
              AddrLocation addLoc;
              addLoc.address = detailReadAddr;
              addLoc.field = MinBalance;
              addLoc.loc = minB;
              auto adv = std::make_shared<AddrLocValue>(
                  std::make_shared<AddrLocation>(addLoc), true);
              cur = insertNode(cur, adv, detailDepIndex, isNew);
            }
          } else {
            cur = insertNode(cur, detailRead, detailDepIndex, isNew);
          }
          if (isNew) (*newNodeCount)++;
        }
      }
      if (isNewAddr) {
        depCheckedAddr[detailReadAddr] = true;
        noHit++;
        readDepIndex++;
      }
      insertDetail2MixTree(cur, readDepIndex, detailDepIndex + 1, fieldHitDep,
                           addrHitDep, depCheckedAddr, noHit, leaves,
                           newNodeCount, round, tx, isExternalTransfer);
      if (isNewAddr) depCheckedAddr[detailReadAddr] = false;
    }
  }
  fieldHitDep[detailRead->addLoc->field] = false;
}
std::shared_ptr<PreplayResTrieNode> insertNode(
    std::shared_ptr<PreplayResTrieNode> cur, std::shared_ptr<AddrLocValue> alv,
    int index, bool &isNew) {
  if (!cur->nodeType) {
    cur->nodeType = alv->addLoc;
    cur->rSeqIndex = index;
    cur->children = NewChildren(alv->addLoc);
  } else {
    if (alv->addLoc->field != Dependence) assert(rSeqIndex == index);
  }
  std::shared_ptr<PreplayResTrieNode> child;
  auto field = alv->addLoc->field;
  if (field == Coinbase) {
    auto value = std::any_cast<evmc::address>(alv->value);
    auto realChild = std::any_cast<
        std::map<evmc::address, std::shared_ptr<PreplayResTrieNode>>>(
        cur->children);
    if (realChild.count(value)) {
      child = realChild[value];
    } else {
      child = std::make_shared<PreplayResTrieNode>();
      child->parent = cur;
      child->value = alv->value;
      realChild[value] = child;
      isNew = true;
    }
    cur->children = realChild;
  } else if (field == Blockhash || field == Balance || field == CodeHash ||
             field == Storage || field == CommittedStorage) {
    auto value = std::any_cast<evmc::bytes32>(alv->value);
    auto realChild = std::any_cast<
        std::map<evmc::bytes32, std::shared_ptr<PreplayResTrieNode>>>(
        cur->children);
    if (realChild.count(value)) {
      child = realChild[value];
    } else {
      child = std::make_shared<PreplayResTrieNode>();
      child->parent = cur;
      child->value = alv->value;
      realChild[value] = child;
      isNew = true;
    }
    cur->children = realChild;
  } else if (field == Exist || field == Empty || field == MinBalance) {
    auto value = std::any_cast<bool>(alv->value);
    auto realChild =
        std::any_cast<std::map<bool, std::shared_ptr<PreplayResTrieNode>>>(
            cur->children);
    if (realChild.count(value)) {
      child = realChild[value];
    } else {
      child = std::make_shared<PreplayResTrieNode>();
      child->parent = cur;
      child->value = alv->value;
      realChild[value] = child;
      isNew = true;
    }
    cur->children = realChild;
  } else if (field == Dependence) {
    auto value = std::any_cast<std::string>(alv->value);
    auto realChild = std::any_cast<
        std::map<std::string, std::shared_ptr<PreplayResTrieNode>>>(
        cur->children);
    if (realChild.count(value)) {
      child = realChild[value];
    } else {
      child = std::make_shared<PreplayResTrieNode>();
      child->parent = cur;
      child->value = alv->value;
      realChild[value] = child;
      isNew = true;
    }
    cur->children = realChild;
  } else {
    std::cout << "Error: Wrong field " << field << std::endl;
    exit(-1);
  }
  return child;
}
void InsertRecord(std::shared_ptr<PreplayResTrie> trie,
                  std::shared_ptr<PreplayResult> round) {
  auto newNodeCount = uint{0};
  auto isNew = false;
  auto cur = trie->root;
  auto record = round->rWRecord;
  auto seqRecord = record->readDetail->readDetailSeq;
  for (auto addrFieldValue : seqRecord) {
    cur = insertNode(cur, addrFieldValue, -1, isNew);
    if (isNew) newNodeCount++;
    isNew = false;
  }
  if (!cur->isLeaf) {
    // cur->nodeType = std::make_shared<AddrLocation>();
    cur->isLeaf = true;
    cur->leafRefCount = 1;
    cur->round = round;
    trie->roundCount += 1;
    auto newLeaves = std::vector<std::shared_ptr<PreplayResTrieNode>>();
    newLeaves.push_back(cur);
    trie->TrackRoundNodes(newLeaves, newNodeCount, round);
  }
}
}  // namespace silkworm