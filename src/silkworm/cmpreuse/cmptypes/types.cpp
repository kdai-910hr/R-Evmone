#include "types.hpp"

#include <sys/types.h>

#include <any>
#include <cstdint>
#include <memory>
#include <string>

#include "evmc/evmc.hpp"
#include "silkworm/cmpreuse/cmptypes/tracerTypes.hpp"
#include "silkworm/cmpreuse/reuseTracerTypes.hpp"
#include "silkworm/cmpreuse/traceTrie.hpp"
#include "silkworm/state/delta.hpp"
#include "silkworm/state/intra_block_state.hpp"
namespace silkworm {
bool IsChainField(int f) { return f < Balance; }
std::string ReuseTracerInfoToString(ReuseTracerInfo f) {
  switch (f) {
    case Blockhash:
      return "blockhash";
    case Coinbase:
      return "coinbase";
    case Timestamp:
      return "timestamp";
    case Number:
      return "number";
    case Difficulty:
      return "difficulty";
    case GasLimit:
      return "gasLimit";
    case Balance:
      return "balance";
    case Nonce:
      return "nonce";
    case CodeHash:
      return "codeHash";
    case Exist:
      return "exist";
    case Empty:
      return "empty";
    case Code:
      return "code";
    case Storage:
      return "storage";
    case CommittedStorage:
      return "committedStorage";
    case Dependence:
      return "dependence";
    case Suicided:
      return "suicided";
    case MinBalance:
      return "minBalance";
    case CodeSize:
      return "codeSize";
    default:
      return "";
  }
}
std::string ReuseBaseStatusToString(ReuseBaseStatus f) {
  switch (f) {
    case Fail:
      return "Fail";
    case NoPreplay:
      return "NoPreplay";
    case Hit:
      return "Hit";
    case Miss:
      return "Miss";
    case Unknown:
      return "Unknown";
    case Undefined:
      return "Undefined";
    default:
      exit(-1);
  }
  return "";
}
std::string HitTypeToString(HitType f) {
  switch (f) {
    case TrieHit:
      return "Trie";
    case MixHit:
      return "Mix";
    case DeltaHit:
      return "Delta";
    case TraceHit:
      return "Trace";
    default:
      return "";
  }
}
std::string HitSubTypeToString(HitSubType t) {
  switch (t) {
    case AllDepHit:
      return "AllDep";
    case AllDetailHit:
      return "AllDetail";
    case PartialHit:
      return "Partial";
    case AllDeltaHit:
      return "AllDelta";
    case PartialDeltaHit:
      return "PartialDelta";
    case NotMixHit:
      return "NotMix";
    case OpHit:
      return "OpHit";
    default:
      std::cout << "Error: Unknown HitSubType " << t << std::endl;
      exit(-1);
  }
}
std::string MissTypeToString(MissType t) {
  switch (t) {
    case TraceMiss:
      return "TraceMiss";
    case MixMiss:
      return "MixMiss";
    case NoMatchMiss:
      return "NoMatchMiss";
    default:
      std::cout << "Error: Known MissType " << t << std::endl;
      exit(-1);
  }
}
// TxResID
std::shared_ptr<std::string> TxResID::Hash() { return hash; }
std::shared_ptr<TxResID> TxResID::Copy() { return shared_from_this(); }
std::string TxResID::String() {
  return to_hex(*txhash) + "_" + std::to_string(int(roundID));
}

// AddrLocation
std::shared_ptr<AddrLocation> AddrLocation::Copy() {
  return shared_from_this();
}
std::string AddrLocation::String() {
  if (IsChainField(field)) {
    if (Blockhash == field)
      return "At " + std::to_string(field) + "." +
             std::to_string(std::any_cast<uint64_t>(loc));
    else
      return "At " + std::to_string(field);
  } else {
    if (field == Storage || field == CommittedStorage)
      return "At " + to_hex(address) + "." + std::to_string(field) + "." +
             to_hex(std::any_cast<evmc::bytes32>(loc));
    else
      return "At " + to_hex(address) + "." + std::to_string(field);
  }
}

// RWRecord
RWRecord::RWRecord(std::map<evmc::address, std::shared_ptr<ReadState>> rstate,
                   std::shared_ptr<ReadChain> rchain,
                   std::map<evmc::address, std::shared_ptr<WriteState>> wstate,
                   std::shared_ptr<ReadDetail> rdetail, bool failed)
    : rState(rstate),
      readDetail(rdetail),
      rChain(rchain),
      wState(wstate),
      failed(failed),
      round(nullptr) {}

// PreplayResTrieNode
int PreplayResTrieNode::GetChildrenCount() {
  auto res = 0;
  auto field = nodeType->field;
  if (field == Coinbase) {
    auto children_ = std::any_cast<
        std::map<evmc::address, std::shared_ptr<PreplayResTrieNode>>>(children);
    res += children_.size();
  } else if (field == Timestamp || field == Number || field == Difficulty ||
             field == GasLimit || field == Nonce) {
    auto children_ =
        std::any_cast<std::map<uint64_t, std::shared_ptr<PreplayResTrieNode>>>(
            children);
    res += children_.size();
  } else if (field == Blockhash || field == Balance || field == CodeHash ||
             field == Storage || field == CommittedStorage) {
    auto children_ = std::any_cast<
        std::map<evmc::bytes32, std::shared_ptr<PreplayResTrieNode>>>(children);
    res += children_.size();
  } else if (field == Exist || field == Empty || field == MinBalance) {
    auto children_ =
        std::any_cast<std::map<bool, std::shared_ptr<PreplayResTrieNode>>>(
            children);
    res += children_.size();
  } else if (field == Dependence) {
    auto children_ = std::any_cast<
        std::map<std::string, std::shared_ptr<PreplayResTrieNode>>>(children);
    res += children_.size();
  }
  if (detailChild) res++;
  return res;
}
int PreplayResTrieNode::removedSelf() {
  assert(GetChildrenCount() == 0);
  auto removed = 1;
  if (!parent) {
    std::cout << "Error: Remove ophan!" << std::endl;
    exit(-1);
  } else {
    auto field = parent->nodeType->field;
    if (isDetail) {
      assert(shared_from_this() == parent->detailChild);
      parent->detailChild.reset();
      parent->rSeqIndex = rSeqIndex;
    } else {
      if (field == Coinbase) {
        auto children_ = std::any_cast<
            std::map<evmc::address, std::shared_ptr<PreplayResTrieNode>>>(
            parent->children);
        auto value_ = std::any_cast<evmc::address>(value);
        assert(children_.count(value_));
        auto parentToChild = children_[value_];
        assert(shared_from_this() == parentToChild);
        children_.erase(value_);
        parent->children = children_;
      } else if (field == Timestamp || field == Number || field == Difficulty ||
                 field == GasLimit || field == Nonce) {
        auto children_ = std::any_cast<
            std::map<uint64_t, std::shared_ptr<PreplayResTrieNode>>>(
            parent->children);
        auto value_ = std::any_cast<uint64_t>(value);
        assert(children_.count(value_));
        auto parentToChild = children_[value_];
        assert(shared_from_this() == parentToChild);
        children_.erase(value_);
        parent->children = children_;
      } else if (field == Blockhash || field == Balance || field == CodeHash ||
                 field == Storage || field == CommittedStorage) {
        auto children_ = std::any_cast<
            std::map<evmc::bytes32, std::shared_ptr<PreplayResTrieNode>>>(
            parent->children);
        auto value_ = std::any_cast<evmc::bytes32>(value);
        assert(children_.count(value_));
        auto parentToChild = children_[value_];
        assert(shared_from_this() == parentToChild);
        children_.erase(value_);
        parent->children = children_;
      } else if (field == Exist || field == Empty || field == MinBalance) {
        auto children_ =
            std::any_cast<std::map<bool, std::shared_ptr<PreplayResTrieNode>>>(
                parent->children);
        auto value_ = std::any_cast<bool>(value);
        assert(children_.count(value_));
        auto parentToChild = children_[value_];
        assert(shared_from_this() == parentToChild);
        children_.erase(value_);
        parent->children = children_;
      } else if (field == Dependence) {
        auto children_ = std::any_cast<
            std::map<std::string, std::shared_ptr<PreplayResTrieNode>>>(
            parent->children);
        auto value_ = std::any_cast<std::string>(value);
        assert(children_.count(value_));
        auto parentToChild = children_[value_];
        assert(shared_from_this() == parentToChild);
        children_.erase(value_);
        parent->children = children_;
      }
    }
    removed += parent->RemoveRecursivelyIfNoChildren();
  }
  return removed;
}
int PreplayResTrieNode::RemoveRecursivelyIfNoChildren() {
  int refCount;
  if (isLeaf) {
    assert(leafRefCount);
    leafRefCount--;
    if (!leafRefCount) round = nullptr;
    refCount = leafRefCount;
  } else {
    refCount = GetChildrenCount();
  }
  if (!refCount)
    return removedSelf();
  else
    return 0;
}

// PreplayResTrie
int64_t PreplayResTrie::GetNodeCount() { return trieNodeCount; }
void PreplayResTrie::TrackRoundNodes(
    std::vector<std::shared_ptr<PreplayResTrieNode>> refNodes,
    uint newNodeCount, std::shared_ptr<PreplayResult> round) {
  if (newNodeCount > 0) {
    auto r = std::make_shared<PreplayResTrieRoundNodes>(
        refNodes, round->roundID, round, nullptr);
    roundRefCount++;
    trieNodeCount += (int64_t)newNodeCount;
    if (!roundRefNodesHead) {
      assert(!roundRefNodesTail);
      roundRefNodesHead = roundRefNodesTail = r;
    } else {
      assert(!roundRefNodesTail->next);
      roundRefNodesTail->next = r;
      roundRefNodesTail = r;
    }
    GCRoundNodes();
  }
}
std::vector<std::shared_ptr<PreplayResult>> PreplayResTrie::GetActiveIRounds() {
  auto rounds = std::vector<std::shared_ptr<PreplayResult>>();
  auto rr = roundRefNodesHead;
  while (rr) {
    rounds.push_back(rr->round);
    rr = rr->next;
  }
  return rounds;
}
int64_t PreplayResTrie::GCRoundNodes() {
  assert(roundRefNodesHead && roundRefNodesTail);
  auto totalRemoved = int64_t{0};
  if (roundRefCount >= 121) {
    auto head = roundRefNodesHead;
    totalRemoved += RemoveRoundNodes(head);
    roundRefNodesHead = head->next;
    // head.reset();
  }
  return totalRemoved;
}
int64_t PreplayResTrie::RemoveRoundNodes(
    std::shared_ptr<PreplayResTrieRoundNodes> rf) {
  auto removedNodes = int64_t(0);
  for (auto n : rf->leafNodes) {
    removedNodes += int64_t(n->RemoveRecursivelyIfNoChildren());
  }
  roundRefCount--;
  trieNodeCount -= removedNodes;
  assert(roundRefCount >= 0);
  assert(trieNodeCount >= 0);
  return removedNodes;
}
// rwRecorderImpl
rwRecorderImpl::rwRecorderImpl(IntraBlockState& db)
    : statedb(db),
      rChain(std::make_shared<ReadChain>()),
      readDetail(std::make_shared<ReadDetail>()) {}
void rwRecorderImpl::UpdateRHeader(ReuseTracerInfo field, std::any val) {
  AddrLocation addLoc;
  addLoc.field = field;
  auto append_ = [&](std::shared_ptr<AddrLocValue> v) {
    readDetail->readAddressAndBlockSeq.push_back(v);
    readDetail->readDetailSeq.push_back(v);
  };
  if (field == Coinbase) {
    if (!rChain->coinbase) {
      auto coinbase = std::any_cast<std::shared_ptr<evmc::address>>(val);
      rChain->coinbase = coinbase;
      auto newAlv = std::make_shared<AddrLocValue>(
          std::make_shared<AddrLocation>(addLoc), *coinbase);
      append_(newAlv);
    }
    return;
  }
  if (field == Timestamp) {
    if (!rChain->timestamp) {
      auto value = std::any_cast<std::shared_ptr<intx::uint256>>(val);
      rChain->timestamp = value;
      auto newAlv = std::make_shared<AddrLocValue>(
          std::make_shared<AddrLocation>(addLoc), (*value)[0]);
      append_(newAlv);
    }
    return;
  }
  if (field == Number) {
    if (!rChain->number) {
      auto value = std::any_cast<std::shared_ptr<intx::uint256>>(val);
      rChain->number = value;
      auto newAlv = std::make_shared<AddrLocValue>(
          std::make_shared<AddrLocation>(addLoc), (*value)[0]);
      append_(newAlv);
      readDetail->isBlockNumberSensitive = true;
    }
    return;
  }
  if (field == Difficulty) {
    if (!rChain->difficulty) {
      auto value = std::any_cast<std::shared_ptr<intx::uint256>>(val);
      rChain->difficulty = value;
      auto newAlv = std::make_shared<AddrLocValue>(
          std::make_shared<AddrLocation>(addLoc), (*value)[0]);
      append_(newAlv);
    }
    return;
  }
  if (field == GasLimit) {
    if (!rChain->gasLimit) {
      auto value = std::any_cast<std::shared_ptr<uint64_t>>(val);
      rChain->gasLimit = value;
      auto newAlv = std::make_shared<AddrLocValue>(
          std::make_shared<AddrLocation>(addLoc), *value);
      append_(newAlv);
    }
    return;
  }
}
void rwRecorderImpl::UpdateRBlockhash(uint64_t num, evmc::bytes32 val) {
  if (!rChain->blockHash.count(num)) {
    rChain->blockHash[num] = val;
    AddrLocation addrLoc;
    addrLoc.field = Blockhash;
    addrLoc.loc = num;
    auto newAlv = std::make_shared<AddrLocValue>(
        std::make_shared<AddrLocation>(addrLoc), val);
    readDetail->readDetailSeq.push_back(newAlv);
    readDetail->readAddressAndBlockSeq.push_back(newAlv);
  }
}
void rwRecorderImpl::UpdateRAccount(evmc::address addr, ReuseTracerInfo field,
                                    std::any val) {
  if (!rState.count(addr)) {
    rState[addr] = std::make_shared<ReadState>();
    AddrLocation readDep;
    readDep.address = addr;
    readDep.field = Dependence;
    auto readDepValue = std::make_shared<AddrLocValue>(
        std::make_shared<AddrLocation>(readDep), statedb.get_code_hash(addr));
    readDetail->readAddressAndBlockSeq.push_back(readDepValue);
  }
  std::any value;
  AddrLocation addLoc;
  addLoc.address = addr;
  addLoc.field = field;
  auto state = rState[addr];
  switch (field) {
    case Balance:
      if (!state->balance) {
        state->balance = std::any_cast<std::shared_ptr<intx::uint256>>(val);
        value = *_Uint256ToHash(state->balance);
      }
      break;
    case Nonce:
      if (!state->nonce) {
        auto nonce = std::any_cast<std::shared_ptr<uint64_t>>(val);
        state->nonce = nonce;
        value = *nonce;
      }
      break;
    case CodeHash:
      if (!state->codeHash) {
        auto codeHash = std::any_cast<std::shared_ptr<evmc::bytes32>>(val);
        state->codeHash = codeHash;
        value = *codeHash;
      }
      break;
    case Exist:
      if (!state->exist) {
        auto exist = std::any_cast<std::shared_ptr<bool>>(val);
        state->exist = exist;
        value = *exist;
      }
      break;
    case Empty:
      if (!state->empty) {
        auto empty = std::any_cast<std::shared_ptr<bool>>(val);
        state->empty = empty;
        value = *empty;
      }
      break;
    default:
      return;
  }
  readDetail->readDetailSeq.push_back(std::make_shared<AddrLocValue>(
      std::make_shared<AddrLocation>(addLoc), value));
}
void rwRecorderImpl::UpdateRStorage(evmc::address addr, ReuseTracerInfo field,
                                    evmc::bytes32 key, evmc::bytes32 val) {
  if (!rState.count(addr)) {
    rState[addr] = std::make_shared<ReadState>();
    AddrLocation readDep;
    readDep.address = addr;
    readDep.field = field;
    auto readDepValue = std::make_shared<AddrLocValue>(
        std::make_shared<AddrLocation>(readDep), statedb.get_code_hash(addr));
    readDetail->readAddressAndBlockSeq.push_back(readDepValue);
  }
  auto state = rState[addr];
  if (field == Storage) {
    if (!state->storage.count(key)) {
      state->storage[key] = val;
      AddrLocation addLoc;
      addLoc.address = addr;
      addLoc.field = field;
      addLoc.loc = key;
      auto newAlv = std::make_shared<AddrLocValue>(
          std::make_shared<AddrLocation>(addLoc), val);
      readDetail->readDetailSeq.push_back(newAlv);
    }
  } else if (field == CommittedStorage) {
    if (!state->committedStorage.count(key)) {
      state->committedStorage[key] = val;
      AddrLocation addLoc;
      addLoc.address = addr;
      addLoc.field = field;
      addLoc.loc = key;
      auto newAlv = std::make_shared<AddrLocValue>(
          std::make_shared<AddrLocation>(addLoc), val);
      readDetail->readDetailSeq.push_back(newAlv);
    }
  }
}
void rwRecorderImpl::UpdateWField(evmc::address addr, ReuseTracerInfo field,
                                  std::any val) {
  auto state = wState[addr];
  if (field == Balance) {
    if (!state->balance) state->itemCount++;
    state->balance = std::any_cast<std::shared_ptr<intx::uint256>>(val);
  } else if (field == Nonce) {
    if (!state->nonce) state->itemCount++;
    state->nonce = std::any_cast<std::shared_ptr<uint64_t>>(val);
  } else if (field == Code) {
    if (!state->code) state->itemCount++;
    state->code = std::any_cast<std::shared_ptr<Bytes>>(val);
  } else if (field == Suicided) {
    state->suicided = std::any_cast<std::shared_ptr<bool>>(val);
  }
}
void rwRecorderImpl::UpdateWStorage(evmc::address addr, evmc::bytes32 key,
                                    evmc::bytes32 val) {
  if (!wState.count(addr)) wState[addr] = std::make_shared<WriteState>();
  if (!wState[addr]->dirtyStorage.count(key)) wState[addr]->itemCount++;
  wState[addr]->dirtyStorage[key] = val;
}
void rwRecorderImpl::UpdateSuicide(evmc::address addr) {
  UpdateWField(addr, Suicided, std::make_shared<bool>(true));
}

// WObjectWeakReference
WObjectWeakReference::WObjectWeakReference(evmc::bytes32 txHash,
                                           evmc::address address,
                                           uint64_t timestamp, uint64_t roundID)
    : txHash(txHash),
      address(address),
      timestamp(timestamp),
      roundID(roundID) {}

// PreplayResults
PreplayResults::PreplayResults()
    : rounds(lru_cache<uint64_t, std::shared_ptr<PreplayResult>>(100)),
      mixTree(std::make_shared<PreplayResTrie>()),
      mixTreeMu(std::make_shared<SimpleTryLock>()),
      traceTrie(nullptr),
      traceTrieMu(std::make_shared<SimpleTryLock>()),
      rWRecordTrie(std::make_shared<PreplayResTrie>()),
      rWRecordTrieMu(std::make_shared<SimpleTryLock>()),
      txPreplay(nullptr) {}

// TxPreplay
TxPreplay::TxPreplay(std::shared_ptr<ReuseTransaction> tx) : tx(tx) {
  txHash = tx->txHash;
  gasPrice = tx->gasPrice;
  gasLimit = tx->gas;
  // timestamp = ;
  preplayResults = std::make_shared<PreplayResults>();
  // preplayResults->txPreplay = shared_from_this();
  // preplayResults->txPreplay = std::make_shared<TxPreplay>(*this);
}
void TxPreplay::SetExternalTransferInfo(std::shared_ptr<RWRecord> rwrecord,
                                        std::shared_ptr<ReuseTransaction> tx) {
  preplayResults->isExternalTransfer =
      IsExternalTransfer(rwrecord->readDetail, tx);
}
std::shared_ptr<PreplayResult> TxPreplay::CreateOrGerRound(uint64_t roundID,
                                                           bool& isNew) {
  auto round = preplayResults->rounds.get(roundID);
  isNew = false;
  if (round) return *round;
  auto roundNew = std::make_shared<PreplayResult>();
  roundNew->roundID = roundID;
  roundNew->txHash = txHash;
  roundNew->gasPrice = gasPrice;
  roundNew->filled = -1;
  preplayResults->rounds.put(roundID, roundNew);
  isNew = true;
  return roundNew;
}
//
bool IsExternalTransfer(std::shared_ptr<ReadDetail> readDetail,
                        std::shared_ptr<ReuseTransaction> tx) {
  if (!tx->to || readDetail->readDetailSeq.size() > 5 ||
      readDetail->readAddressAndBlockSeq.size() > 2)
    return false;
  for (auto alv : readDetail->readDetailSeq) {
    if (alv->addLoc->field == CodeHash) {
      if (alv->addLoc->address != *(tx->to)) return false;
      auto value = std::any_cast<evmc::bytes32>(alv->value);
      if (value != evmc::bytes32{}) return false;
    }
  }
  return true;
}
std::any NewChildren(std::shared_ptr<AddrLocation> nodeType) {
  auto t = nodeType->field;
  if (t == Coinbase)
    return std::map<evmc::address, std::shared_ptr<PreplayResTrieNode>>();
  else if (t == Timestamp || t == Number || t == Difficulty || t == GasLimit ||
           t == Nonce)
    return std::map<uint64_t, std::shared_ptr<PreplayResTrieNode>>();
  else if (t == Blockhash || t == Balance || t == CodeHash || t == Storage ||
           t == CommittedStorage)
    return std::map<evmc::bytes32, std::shared_ptr<PreplayResTrieNode>>();
  else if (t == Exist || t == Empty || t == MinBalance)
    return std::map<bool, std::shared_ptr<PreplayResTrieNode>>();
  else if (t == Dependence)
    return std::map<std::string, std::shared_ptr<PreplayResTrieNode>>();
  else {
    std::cout << "Error: Wrong field " << t << std::endl;
    exit(-1);
  }
  return -1;
}
}  // namespace silkworm