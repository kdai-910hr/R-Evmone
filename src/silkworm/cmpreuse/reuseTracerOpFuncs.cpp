#include "reuseTracerOpFuncs.hpp"

#include <cstdint>

#include "silkworm/cmpreuse/reuseTracerTypes.hpp"

namespace silkworm {
std::shared_ptr<intx::uint256> uint256_0 = std::make_shared<intx::uint256>(0);
std::shared_ptr<intx::uint256> uint256_1 = std::make_shared<intx::uint256>(1);
std::shared_ptr<intx::uint256> uint256_2 = std::make_shared<intx::uint256>(2);
std::shared_ptr<intx::uint256> uint256_31 = std::make_shared<intx::uint256>(31);
std::shared_ptr<intx::uint256> uint256_255 =
    std::make_shared<intx::uint256>(255);
std::shared_ptr<intx::uint256> uint256_256 =
    std::make_shared<intx::uint256>(256);
std::shared_ptr<intx::uint256> tt255 =
    std::make_shared<intx::uint256>(intx::exp(*uint256_2, *uint256_255));
std::shared_ptr<intx::uint256> tt256 =
    std::make_shared<intx::uint256>(intx::exp(*uint256_2, *uint256_256));
std::shared_ptr<intx::uint256> tt256m1 =
    std::make_shared<intx::uint256>(*tt256 - *uint256_1);

//  To judge whether uint256 is unsigned
// constexpr auto top_word_idx = uint<N>::num_words - 1;
//     const auto x_neg = static_cast<int64_t>(x[top_word_idx]) < 0;

static bool Int256Neg(intx::uint256 x) { return (x[3] >> 63) & 1; }
static int Int256Cmp(intx::uint256 x, intx::uint256 y) {
  if (x == y) return 0;
  auto x_neg = Int256Neg(x);
  auto y_neg = Int256Neg(y);
  auto x_abs = intx::uint256(x);
  auto y_abs = intx::uint256(y);
  if (x_neg) x_abs[3] ^= ((uint64_t)1 << 63);
  if (y_neg) y_abs[3] ^= ((uint64_t)1 << 63);
  if (x_neg == y_neg) {
    auto ret = x_abs > y_abs ? 1 : -1;
    ret = x_neg ? -ret : ret;
    return ret;
  } else if (x_neg)
    return -1;
  else
    return 1;
}
static intx::uint256 Int256Not(intx::uint256 x) {
  auto x_neg = Int256Neg(x);
  auto x_abs = intx::uint256(x);
  if (x_neg) return x_abs - *uint256_1;
  auto z = x_abs + *uint256_1;
  z[3] ^= ((uint64_t)1 << 63);
  return z;
}
static intx::uint256 Int256AndNot(intx::uint256 x, intx::uint256 y) {
  auto x_neg = Int256Neg(x);
  auto y_neg = Int256Neg(y);
  auto x_abs = intx::uint256(x);
  auto y_abs = intx::uint256(y);
  if (x_neg) x_abs[3] ^= ((uint64_t)1 << 63);
  if (y_neg) y_abs[3] ^= ((uint64_t)1 << 63);
  if (x_neg == y_neg) {
    if (x_neg) {
      x_abs -= *uint256_1;
      y_abs -= *uint256_1;
      return Int256Not(x_abs) & y_abs;
    }
    return x_abs & Int256Not(y_abs);
  }
  if (x_neg) {
    x_abs -= *uint256_1;
    auto z = (x_abs | y_abs) + *uint256_1;
    z[3] ^= ((uint64_t)1 << 63);
    return z;
  }
  y_abs -= *uint256_1;
  return x_abs & y_abs;
}
static intx::uint256 Int256Xor(intx::uint256 x, intx::uint256 y) {
  auto x_neg = Int256Neg(x);
  auto y_neg = Int256Neg(y);
  auto x_abs = intx::uint256(x);
  auto y_abs = intx::uint256(y);
  if (x_neg) x_abs[3] ^= ((uint64_t)1 << 63);
  if (y_neg) y_abs[3] ^= ((uint64_t)1 << 63);
  if (x_neg == y_neg) {
    if (x_neg) {
      x_abs -= *uint256_1;
      y_abs -= *uint256_1;
    }
    return x_abs ^ y_abs;
  }
  if (x_neg) {
    auto tmp = y_abs;
    y_abs = x_abs;
    x_abs = tmp;
  }
  y_abs -= *uint256_1;
  auto z = (x_abs ^ y_abs) + *uint256_1;
  z[3] ^= ((uint64_t)1 << 63);
  return z;
}
static intx::uint256 Int256And(intx::uint256 x, intx::uint256 y) {
  auto x_neg = Int256Neg(x);
  auto y_neg = Int256Neg(y);
  auto x_abs = intx::uint256(x);
  auto y_abs = intx::uint256(y);
  if (x_neg) x[3] ^= ((uint64_t)1 << 63);
  if (y_neg) y[3] ^= ((uint64_t)1 << 63);
  if (x_neg == y_neg) {
    if (x_neg) {
      x_abs -= *uint256_1;
      y_abs -= *uint256_1;
      auto z = (x_abs | y_abs) + *uint256_1;
      z[3] ^= ((uint64_t)1 << 63);
      return z;
    }
    return x_abs & y_abs;
  }
  if (x_neg) {
    auto tmp = y_abs;
    y_abs = x_abs;
    x_abs = tmp;
  }
  y_abs -= *uint256_1;
  return Int256AndNot(x_abs, y_abs);
}
static intx::uint256 Int256Or(intx::uint256 x, intx::uint256 y) {
  auto x_neg = Int256Neg(x);
  auto y_neg = Int256Neg(y);
  auto x_abs = intx::uint256(x);
  auto y_abs = intx::uint256(y);
  if (x_neg) x[3] ^= ((uint64_t)1 << 63);
  if (y_neg) y[3] ^= ((uint64_t)1 << 63);
  if (x_neg == y_neg) {
    if (x_neg) {
      x_abs -= *uint256_1;
      y_abs -= *uint256_1;
      auto z = (x_abs & y_abs) + *uint256_1;
      z[3] ^= ((uint64_t)1 << 63);
      return z;
    }
    return x_abs | y_abs;
  }
  if (x_neg) {
    auto tmp = y_abs;
    y_abs = x_abs;
    x_abs = tmp;
  }
  y_abs -= *uint256_1;
  auto z = x_abs | Int256Not(y_abs);
  z[3] ^= ((uint64_t)1 << 63);
  return z;
}
static intx::uint256 Int256Add(intx::uint256 x, intx::uint256 y) {
  auto x_neg = Int256Neg(x);
  auto y_neg = Int256Neg(y);
  auto x_abs = intx::uint256(x);
  auto y_abs = intx::uint256(y);
  if (x_neg) x_abs[3] ^= ((uint64_t)1 << 63);
  if (y_neg) y_abs[3] ^= ((uint64_t)1 << 63);
  if (x_neg == y_neg) {
    auto z = x_abs + y_abs;
    if (x_neg) z[3] ^= ((uint64_t)1 << 63);
    return z;
  }
  intx::uint256 z;
  if (x_abs >= y_abs)
    z = x_abs - y_abs;
  else {
    x_neg = -x_neg;
    z = y_abs - x_abs;
  }
  if (x_abs != y_abs && x_neg) z[3] ^= ((uint64_t)1 << 63);
  return z;
}
static intx::uint256 Int256Sub(intx::uint256 x, intx::uint256 y) {
  auto x_neg = Int256Neg(x);
  auto y_neg = Int256Neg(y);
  auto x_abs = intx::uint256(x);
  auto y_abs = intx::uint256(y);
  if (x_neg) x_abs[3] ^= ((uint64_t)1 << 63);
  if (y_neg) y_abs[3] ^= ((uint64_t)1 << 63);
  if (x_neg != y_neg) {
    if (x_neg) {
      auto z = x_abs + y_abs;
      z[3] ^= ((uint64_t)1 << 63);
      return z;
    }
    return x_abs + y_abs;
  }
  intx::uint256 z;
  if (x_abs >= y_abs)
    z = x_abs - y_abs;
  else {
    x_neg = !x_neg;
    z = y_abs - x_abs;
  }
  if (x_abs != y_abs && x_neg) z[3] ^= ((uint64_t)1 << 63);
  return z;
}
static intx::uint256 Int256Mul(intx::uint256 x, intx::uint256 y) {
  auto x_neg = Int256Neg(x);
  auto y_neg = Int256Neg(y);
  auto x_abs = intx::uint256(x);
  auto y_abs = intx::uint256(y);
  if (x_neg) x_abs[3] ^= ((uint64_t)1 << 63);
  if (y_neg) y_abs[3] ^= ((uint64_t)1 << 63);
  auto z = x_abs * y_abs;
  if (x_neg != y_neg) z[3] ^= ((uint64_t)1 << 63);
  return z;
}
static intx::uint256 Int256Div(intx::uint256 x, intx::uint256 y) {
  auto x_neg = Int256Neg(x);
  auto y_neg = Int256Neg(y);
  auto x_abs = intx::uint256(x);
  auto y_abs = intx::uint256(y);
  if (x_neg) x_abs[3] ^= ((uint64_t)1 << 63);
  if (y_neg) y_abs[3] ^= ((uint64_t)1 << 63);
  if (y_abs == *uint256_0) {
    std::cout << "Error: Division by zero!" << std::endl;
    exit(-1);
  }
  auto z = x_abs / y_abs;
  if (x_neg != y_neg) z[3] ^= ((uint64_t)1 << 63);
  return z;
}
static intx::uint256 Int256Mod(intx::uint256 x, intx::uint256 y) {
  auto x_neg = Int256Neg(x);
  auto y_neg = Int256Neg(y);
  auto x_abs = intx::uint256(x);
  auto y_abs = intx::uint256(y);
  if (x_neg) x_abs[3] ^= ((uint64_t)1 << 63);
  if (y_neg) y_abs[3] ^= ((uint64_t)1 << 63);
  if (y_abs == *uint256_0) {
    std::cout << "Error: Division by zero!" << std::endl;
    exit(-1);
  }
  auto z = x_abs % y_abs;
  if (x_neg != y_neg) z[3] ^= ((uint64_t)1 << 63);
  return z;
}
static std::shared_ptr<intx::uint256> U256(intx::uint256 x) {  // may be wrong
  return std::make_shared<intx::uint256>(Int256Add(x, *tt256m1));
}
static std::shared_ptr<intx::uint256> S256(std::shared_ptr<intx::uint256> x) {
  if (Int256Cmp(*x, *tt255) < 0) return x;
  return std::make_shared<intx::uint256>(Int256Sub(*x, *tt256));
}

std::any fLoad(std::shared_ptr<ExecEnv> env) {
  auto addr = (std::any_cast<std::shared_ptr<MultiTypedValue>>(env->inputs[0]))
                  ->GetAddress();
  auto variant = env->config->variant;
  if (variant == "Nonce")
    return std::make_shared<uint64_t>(env->state.get_nonce(addr));
  else if (variant == "Balance")
    return std::make_shared<intx::uint256>(
        intx::uint256(env->state.get_balance(addr)));
  else if (variant == "Exist")
    return std::make_shared<bool>(env->state.exists(addr));
  else if (variant == "Empty")
    return std::make_shared<bool>(env->state.is_dead(addr));
  else if (variant == "CodeHash")
    return std::make_shared<evmc::bytes32>(env->state.get_code_hash(addr));
  else if (variant == "CodeSize")
    return std::make_shared<intx::uint256>(
        (uint64_t)(env->state.get_code(addr).size()), (uint64_t)0, (uint64_t)0,
        (uint64_t)0);
  else if (variant == "Code")
    return std::make_shared<ByteView>(env->state.get_code(addr));
  else if (variant == "State") {
    auto key = (std::any_cast<std::shared_ptr<MultiTypedValue>>(env->inputs[0]))
                   ->GetHash();
    return std::make_shared<evmc::bytes32>(
        env->state.get_current_storage(addr, key));
  } else if (variant == "CommittedState") {
    auto key = (std::any_cast<std::shared_ptr<MultiTypedValue>>(env->inputs[1]))
                   ->GetHash();
    return std::make_shared<evmc::bytes32>(
        env->state.get_original_storage(addr, key));
  } else {
    std::cout << "Error: Unknown fLoad variant!" << std::endl;
    exit(-1);
  }
  return nullptr;
}

std::any fStore(std::shared_ptr<ExecEnv> env) {
  auto addr = (std::any_cast<std::shared_ptr<MultiTypedValue>>(env->inputs[0]))
                  ->GetAddress();
  auto variant = env->config->variant;
  if (variant == "Nonce") {
    auto nonce = *std::any_cast<std::shared_ptr<uint16_t>>(env->inputs[1]);
    env->state.set_nonce(addr, nonce);
  } else if (variant == "Balance") {
    auto balance =
        *std::any_cast<std::shared_ptr<intx::uint256>>(env->inputs[1]);
    env->state.set_balance(addr, balance);
  } else if (variant == "Code") {
    auto code = *std::any_cast<std::shared_ptr<ByteView>>(env->inputs[1]);
    env->state.set_code(addr, code);
  } else if (variant == "State") {
    auto key = (std::any_cast<std::shared_ptr<MultiTypedValue>>(env->inputs[1]))
                   ->GetHash();
    auto value =
        (std::any_cast<std::shared_ptr<MultiTypedValue>>(env->inputs[2]))
            ->GetHash();
    env->state.set_storage(addr, key, value);
  } else if (variant == "Suicide")
    env->state.record_suicide(addr);
  else if (variant == "Log") {
    auto log = env->GetNewLog();
    log->address = addr;
    log->data = *std::any_cast<std::shared_ptr<Bytes>>(env->inputs[1]);
    if (env->inputs.size() > 2) {
      auto topics = env->GetNewHashArray();
      for (int i = 2; i < (int)(env->inputs.size()); i++) {
        topics.push_back(
            (std::any_cast<std::shared_ptr<MultiTypedValue>>(env->inputs[i]))
                ->GetHash());
      }
      log->topics = topics;
    }
    env->state.add_log(*log);
  } else if (variant == "Failed" || variant == "GasUsed") {  // do nothing
  } else {
    std::cout << "Error: Unknown fStore variant!" << std::endl;
    exit(-1);
  }
  return nullptr;
}
std::any fRead(std::shared_ptr<ExecEnv> env) {
  auto variant = env->config->variant;
  if (variant == "Coinbase")
    return std::make_shared<evmc::address>(env->header.beneficiary);
  else if (variant == "Timestamp")
    return std::make_shared<intx::uint256>(env->header.timestamp);
  else if (variant == "BlockNumber")
    return std::make_shared<intx::uint256>(env->header.number);
  else if (variant == "Difficulty")
    return std::make_shared<intx::uint256>(env->header.difficulty);
  else if (variant == "GasLimit")
    return std::make_shared<intx::uint256>(env->header.gas_limit);
  else if (variant == "BlockHash") {
    // auto num =
    //     (std::any_cast<std::shared_ptr<MultiTypedValue>>(env->inputs[0]))
    //         ->GetUint256();
    // auto currentBlockNumber =
    //     std::make_shared<intx::uint256>(env->header.number);
    // auto n = std::make_shared<intx::uint256>(
    //     *currentBlockNumber - *std::make_shared<intx::uint256>(257));
    // if (num > n && num < currentBlockNumber)
    //     return std::make_shared<evmc::bytes32>(env->getHash((*num)[0]));
    // else
    return std::make_shared<evmc::bytes32>();
  } else {
    std::cout << "Error: Unknown fRead variant!" << std::endl;
    exit(-1);
  }
  return nullptr;
}
std::any fEqualUint256(std::shared_ptr<ExecEnv> env) {
  auto lhs = (std::any_cast<std::shared_ptr<MultiTypedValue>>(env->inputs[0]))
                 ->GetUint256();
  auto rhs = (std::any_cast<std::shared_ptr<MultiTypedValue>>(env->inputs[1]))
                 ->GetUint256();
  return std::make_shared<bool>(*lhs == *rhs);
}
std::any fGEUint256(std::shared_ptr<ExecEnv> env) {
  auto lhs = (std::any_cast<std::shared_ptr<MultiTypedValue>>(env->inputs[0]))
                 ->GetUint256();
  auto rhs = (std::any_cast<std::shared_ptr<MultiTypedValue>>(env->inputs[1]))
                 ->GetUint256();
  // return std::make_shared<bool>(Int256Cmp(*lhs, *rhs) >= 0);
  return std::make_shared<bool>(*lhs >= *rhs);
}
std::any fSubUint256(std::shared_ptr<ExecEnv> env) {
  auto lhs = (std::any_cast<std::shared_ptr<MultiTypedValue>>(env->inputs[0]))
                 ->GetUint256();
  auto rhs = (std::any_cast<std::shared_ptr<MultiTypedValue>>(env->inputs[1]))
                 ->GetUint256();
  // return std::make_shared<intx::uint256>(Int256Sub(*lhs, *rhs));
  return std::make_shared<intx::uint256>(*lhs - *rhs);
}
std::any fAddUint256(std::shared_ptr<ExecEnv> env) {
  auto lhs = (std::any_cast<std::shared_ptr<MultiTypedValue>>(env->inputs[0]))
                 ->GetUint256();
  auto rhs = (std::any_cast<std::shared_ptr<MultiTypedValue>>(env->inputs[1]))
                 ->GetUint256();
  // return std::make_shared<intx::uint256>(Int256Add(*lhs, *rhs));
  return std::make_shared<intx::uint256>(*lhs + *rhs);
}
std::any fMulUint256(std::shared_ptr<ExecEnv> env) {
  auto lhs = (std::any_cast<std::shared_ptr<MultiTypedValue>>(env->inputs[0]))
                 ->GetUint256();
  auto rhs = (std::any_cast<std::shared_ptr<MultiTypedValue>>(env->inputs[1]))
                 ->GetUint256();
  // return std::make_shared<intx::uint256>(Int256Mul(*lhs, *rhs));
  return std::make_shared<intx::uint256>(*lhs * *rhs);
}
std::any fDivUint256(std::shared_ptr<ExecEnv> env) {
  auto lhs = (std::any_cast<std::shared_ptr<MultiTypedValue>>(env->inputs[0]))
                 ->GetUint256();
  auto rhs = (std::any_cast<std::shared_ptr<MultiTypedValue>>(env->inputs[1]))
                 ->GetUint256();
  // return std::make_shared<intx::uint256>(Int256Div(*lhs, *rhs));
  return std::make_shared<intx::uint256>(*lhs / *rhs);
}
std::any fLowestByteUint256(std::shared_ptr<ExecEnv> env) {
  auto v = *(std::any_cast<std::shared_ptr<MultiTypedValue>>(env->inputs[0]))
                ->GetUint256();
  auto ret = std::make_shared<Bytes>();
  ret->append({static_cast<uint8_t>(v[0] & 0xFF)});
  return ret;
}
std::any fCropUint256Address(std::shared_ptr<ExecEnv> env) {
  return std::make_shared<evmc::address>(*_Uint256ToAddress(
      (std::any_cast<std::shared_ptr<MultiTypedValue>>(env->inputs[0]))
          ->GetUint256()));
}
std::any fByteArrayToUint256(std::shared_ptr<ExecEnv> env) {
  uint64_t a = 0, b = 0, c = 0, d = 0;
  auto bytes_ = *std::any_cast<std::shared_ptr<Bytes>>(env->inputs[0]);
  int len = bytes_.size();
  for (int i = 0; i < len; i++) {
    switch (i / 8) {
      case 0:
        a = (a << 8) + bytes_[i % 8];
        break;
      case 1:
        b = (b << 8) + bytes_[8 + i % 8];
        break;
      case 2:
        c = (c << 8) + bytes_[16 + i % 8];
        break;
      case 3:
        d = (d << 8) + bytes_[24 + i % 8];
        break;
      default:
        break;
    }
  }
  return std::make_shared<intx::uint256>(a, b, c, d);
}
std::any fUint256To32Bytes(std::shared_ptr<ExecEnv> env) {
  return _Uint256ToHash(
      (std::any_cast<std::shared_ptr<MultiTypedValue>>(env->inputs[0]))
          ->GetUint256());
}
std::any fU256Uint256(std::shared_ptr<ExecEnv> env) {
  return U256(*(std::any_cast<std::shared_ptr<MultiTypedValue>>(env->inputs[0]))
                   ->GetUint256());
}
std::any fBitLenUint256(std::shared_ptr<ExecEnv> env) {
  auto v = (std::any_cast<std::shared_ptr<MultiTypedValue>>(env->inputs[0]))
               ->GetUint256();
  int cnt = 0;
  for (int i = 0; i < 4; i++) {
    auto tmp = static_cast<uint64_t>((*v)[i]);
    while (tmp > 0) {
      cnt++;
      tmp >>= 8;
    }
  }
  return std::make_shared<int>(cnt);
}

// EVMFunc
std::any fEVMAdd(std::shared_ptr<ExecEnv> env) {
  auto x = (std::any_cast<std::shared_ptr<MultiTypedValue>>(env->inputs[0]))
               ->GetUint256();
  auto y = (std::any_cast<std::shared_ptr<MultiTypedValue>>(env->inputs[1]))
               ->GetUint256();
  // return U256(Int256Add(*x, *y));
  return std::make_shared<intx::uint256>(*x + *y);
}
std::any fEVMSub(std::shared_ptr<ExecEnv> env) {
  auto x = (std::any_cast<std::shared_ptr<MultiTypedValue>>(env->inputs[0]))
               ->GetUint256();
  auto y = (std::any_cast<std::shared_ptr<MultiTypedValue>>(env->inputs[1]))
               ->GetUint256();
  // return U256(Int256Sub(*x, *y));
  return std::make_shared<intx::uint256>(*x - *y);
}
std::any fEVMMul(std::shared_ptr<ExecEnv> env) {
  auto x = (std::any_cast<std::shared_ptr<MultiTypedValue>>(env->inputs[0]))
               ->GetUint256();
  auto y = (std::any_cast<std::shared_ptr<MultiTypedValue>>(env->inputs[1]))
               ->GetUint256();
  // return U256(Int256Mul(*x, *y));
  return std::make_shared<intx::uint256>(*x * *y);
}
std::any fEVMDiv(std::shared_ptr<ExecEnv> env) {
  auto x = (std::any_cast<std::shared_ptr<MultiTypedValue>>(env->inputs[0]))
               ->GetUint256();
  auto y = (std::any_cast<std::shared_ptr<MultiTypedValue>>(env->inputs[1]))
               ->GetUint256();
  std::cout << "EVMDIV: \n"
            << to_string(*x) << "\n"
            << to_string(*y) << std::endl;
  if (*y == *uint256_0)
    return uint256_0;
  else
    // return U256(Int256Div(*x, *y));
    return std::make_shared<intx::uint256>(*x / *y);
}
std::any fEVMSdiv(std::shared_ptr<ExecEnv> env) {
  auto x = (std::any_cast<std::shared_ptr<MultiTypedValue>>(env->inputs[0]))
               ->GetUint256();
  auto y = (std::any_cast<std::shared_ptr<MultiTypedValue>>(env->inputs[1]))
               ->GetUint256();
  x = S256(x);
  y = S256(y);
  if (*x == *uint256_0 || *y == *uint256_0)
    return uint256_0;
  else
    // return U256(Int256Div(*x, *y));
    return std::make_shared<intx::uint256>(intx::sdivrem(*x, *y).quot);
}
std::any fEVMMod(std::shared_ptr<ExecEnv> env) {
  auto x = (std::any_cast<std::shared_ptr<MultiTypedValue>>(env->inputs[0]))
               ->GetUint256();
  auto y = (std::any_cast<std::shared_ptr<MultiTypedValue>>(env->inputs[1]))
               ->GetUint256();
  if (*y == *uint256_0)
    return uint256_0;
  else
    // return U256(Int256Mod(*x, *y));
    return std::make_shared<intx::uint256>(*x % *y);
}
std::any fEVMSmod(std::shared_ptr<ExecEnv> env) {
  auto x = (std::any_cast<std::shared_ptr<MultiTypedValue>>(env->inputs[0]))
               ->GetUint256();
  auto y = (std::any_cast<std::shared_ptr<MultiTypedValue>>(env->inputs[1]))
               ->GetUint256();
  x = S256(x);
  y = S256(y);
  if (*y == *uint256_0)
    return uint256_0;
  else
    // return U256(Int256Mod(*x, *y));
    return std::make_shared<intx::uint256>(intx::sdivrem(*x, *y).rem);
}
std::any fEVMAddmod(std::shared_ptr<ExecEnv> env) {
  auto x = (std::any_cast<std::shared_ptr<MultiTypedValue>>(env->inputs[0]))
               ->GetUint256();
  auto y = (std::any_cast<std::shared_ptr<MultiTypedValue>>(env->inputs[1]))
               ->GetUint256();
  auto z = (std::any_cast<std::shared_ptr<MultiTypedValue>>(env->inputs[2]))
               ->GetUint256();
  if (*z == *uint256_0)
    return uint256_0;
  else
    return std::make_shared<intx::uint256>(intx::addmod(*x, *y, *z));
}
std::any fEVMMulmod(std::shared_ptr<ExecEnv> env) {
  auto x = (std::any_cast<std::shared_ptr<MultiTypedValue>>(env->inputs[0]))
               ->GetUint256();
  auto y = (std::any_cast<std::shared_ptr<MultiTypedValue>>(env->inputs[1]))
               ->GetUint256();
  auto z = (std::any_cast<std::shared_ptr<MultiTypedValue>>(env->inputs[2]))
               ->GetUint256();
  if (*z == *uint256_0)
    return uint256_0;
  else
    return std::make_shared<intx::uint256>(intx::mulmod(*x, *y, *z));
}

std::any fSha3(std::shared_ptr<ExecEnv> env) {
  // PASS
  return std::make_shared<intx::uint256>(0);
}
std::any fEVMExp(std::shared_ptr<ExecEnv> env) {
  auto base = (std::any_cast<std::shared_ptr<MultiTypedValue>>(env->inputs[0]))
                  ->GetUint256();
  auto exponent =
      (std::any_cast<std::shared_ptr<MultiTypedValue>>(env->inputs[1]))
          ->GetUint256();
  return std::make_shared<intx::uint256>(intx::exp(*base, *exponent));
  // if (*exponent < *uint256_1)
  //     return uint256_1;
  // else if (*base == *uint256_0)
  //     return uint256_0;
  // else if (*exponent == *uint256_1)
  //     return base;
  // else {
  //     auto neg = Int256Neg(*base);
  //     auto base_abs = intx::uint256(*base);
  //     if (neg)
  //         base_abs[3] ^= ((uint64_t)1 << 63);
  //     if (neg && (*exponent % *uint256_2) == *uint256_0)
  //         neg = 0;
  //     auto z = intx::exp(base_abs, *exponent);
  //     if (neg)
  //         z[3] ^= ((uint64_t)1 << 63);
  //     return std::make_shared<intx::uint256>(z);
}

std::any fEVMSignExtend(std::shared_ptr<ExecEnv> env) {
  auto back = (std::any_cast<std::shared_ptr<MultiTypedValue>>(env->inputs[0]))
                  ->GetUint256();
  auto num = (std::any_cast<std::shared_ptr<MultiTypedValue>>(env->inputs[1]))
                 ->GetUint256();
  if (Int256Cmp(*back, *uint256_31) < 0) {
    uint bit = (*back)[0] * 8 + 7;
    auto mask = (*uint256_1 << bit) - *uint256_1;
    if (((*num)[bit / 64] >> (bit % 64)) & 1)
      return U256(Int256Or(*num, Int256Not(mask)));
    else
      return U256(Int256And(*num, mask));
  }
  return std::make_shared<intx::uint256>(*num);
}
std::any fEVMLt(std::shared_ptr<ExecEnv> env) {
  auto x = (std::any_cast<std::shared_ptr<MultiTypedValue>>(env->inputs[0]))
               ->GetUint256();
  auto y = (std::any_cast<std::shared_ptr<MultiTypedValue>>(env->inputs[1]))
               ->GetUint256();
  // if (Int256Cmp(*x, *y) < 0)
  if (*x < *y)
    return uint256_1;
  else
    return uint256_0;
}
std::any fEVMGt(std::shared_ptr<ExecEnv> env) {
  auto x = (std::any_cast<std::shared_ptr<MultiTypedValue>>(env->inputs[0]))
               ->GetUint256();
  auto y = (std::any_cast<std::shared_ptr<MultiTypedValue>>(env->inputs[1]))
               ->GetUint256();
  // if (Int256Cmp(*x, *y) > 0)
  if (*x > *y)
    return uint256_1;
  else
    return uint256_0;
}
std::any fEVMSlt(std::shared_ptr<ExecEnv> env) {
  auto x = (std::any_cast<std::shared_ptr<MultiTypedValue>>(env->inputs[0]))
               ->GetUint256();
  auto y = (std::any_cast<std::shared_ptr<MultiTypedValue>>(env->inputs[1]))
               ->GetUint256();
  auto xSign = Int256Cmp(*x, *tt255);
  auto ySign = Int256Cmp(*y, *tt255);
  if (xSign >= 0 && ySign < 0)
    return uint256_1;
  else if (xSign < 0 && ySign >= 0)
    return uint256_0;
  else {
    if (Int256Cmp(*x, *y) < 0)
      return uint256_1;
    else
      return uint256_0;
  }
}
std::any fEVMSgt(std::shared_ptr<ExecEnv> env) {
  auto x = (std::any_cast<std::shared_ptr<MultiTypedValue>>(env->inputs[0]))
               ->GetUint256();
  auto y = (std::any_cast<std::shared_ptr<MultiTypedValue>>(env->inputs[1]))
               ->GetUint256();
  auto xSign = Int256Cmp(*x, *tt255);
  auto ySign = Int256Cmp(*y, *tt255);
  if (xSign >= 0 && ySign < 0)
    return uint256_0;
  else if (xSign < 0 && ySign >= 0)
    return uint256_1;
  else {
    if (Int256Cmp(*x, *y) > 0)
      return uint256_1;
    else
      return uint256_0;
  }
}
std::any fEVMEq(std::shared_ptr<ExecEnv> env) {
  auto x = (std::any_cast<std::shared_ptr<MultiTypedValue>>(env->inputs[0]))
               ->GetUint256();
  auto y = (std::any_cast<std::shared_ptr<MultiTypedValue>>(env->inputs[1]))
               ->GetUint256();
  if (Int256Cmp(*x, *y) == 0)
    return uint256_1;
  else
    return uint256_0;
}
std::any fIszeroUint256(std::shared_ptr<ExecEnv> env) {
  auto x = (std::any_cast<std::shared_ptr<MultiTypedValue>>(env->inputs[0]))
               ->GetUint256();
  if (*x == *uint256_0) return uint256_1;
  // return uint256_0;
  else
    return uint256_0;
}
std::any fEVMIszero(std::shared_ptr<ExecEnv> env) {
  auto x = (std::any_cast<std::shared_ptr<MultiTypedValue>>(env->inputs[0]))
               ->GetUint256();
  if (*x == *uint256_0)
    return uint256_1;
  else
    return uint256_0;
}
std::any fEVMAnd(std::shared_ptr<ExecEnv> env) {
  auto x = (std::any_cast<std::shared_ptr<MultiTypedValue>>(env->inputs[0]))
               ->GetUint256();
  auto y = (std::any_cast<std::shared_ptr<MultiTypedValue>>(env->inputs[1]))
               ->GetUint256();
  return std::make_shared<intx::uint256>(Int256And(*x, *y));
}
std::any fEVMOr(std::shared_ptr<ExecEnv> env) {
  auto x = (std::any_cast<std::shared_ptr<MultiTypedValue>>(env->inputs[0]))
               ->GetUint256();
  auto y = (std::any_cast<std::shared_ptr<MultiTypedValue>>(env->inputs[1]))
               ->GetUint256();
  // return std::make_shared<intx::uint256>(Int256Or(*x, *y));
  return std::make_shared<intx::uint256>(*x | *y);
}
std::any fEVMXor(std::shared_ptr<ExecEnv> env) {
  auto x = (std::any_cast<std::shared_ptr<MultiTypedValue>>(env->inputs[0]))
               ->GetUint256();
  auto y = (std::any_cast<std::shared_ptr<MultiTypedValue>>(env->inputs[1]))
               ->GetUint256();
  // return std::make_shared<intx::uint256>(Int256Xor(*x, *y));
  return std::make_shared<intx::uint256>(*x ^ *y);
}
std::any fEVMNot(std::shared_ptr<ExecEnv> env) {
  auto x = (std::any_cast<std::shared_ptr<MultiTypedValue>>(env->inputs[0]))
               ->GetUint256();
  // return std::make_shared<intx::uint256>(Int256Xor(*x, *y));
  return std::make_shared<intx::uint256>(~(*x));
}
std::any fEVMByte(std::shared_ptr<ExecEnv> env) {
  auto x = (std::any_cast<std::shared_ptr<MultiTypedValue>>(env->inputs[0]))
               ->GetUint256();
  auto y = (std::any_cast<std::shared_ptr<MultiTypedValue>>(env->inputs[1]))
               ->GetUint256();
  uint64_t byte_mask = 0;
  if (*x < *std::make_shared<intx::uint256>(32)) byte_mask = 0xff;
  auto index = 31 - static_cast<unsigned>((*x)[0] % 32);
  auto word = (*y)[index / 8];
  auto byte_index = index % 8;
  auto byte = (word >> (byte_index * 8)) & byte_mask;
  return std::make_shared<intx::uint256>(byte);
  // return nullptr;
}
std::any fEVMSHL(std::shared_ptr<ExecEnv> env) {
  auto x = (std::any_cast<std::shared_ptr<MultiTypedValue>>(env->inputs[0]))
               ->GetUint256();
  auto y = (std::any_cast<std::shared_ptr<MultiTypedValue>>(env->inputs[1]))
               ->GetUint256();
  return std::make_shared<intx::uint256>(*y << *x);
}
std::any fEVMSHR(std::shared_ptr<ExecEnv> env) {
  auto x = (std::any_cast<std::shared_ptr<MultiTypedValue>>(env->inputs[0]))
               ->GetUint256();
  auto y = (std::any_cast<std::shared_ptr<MultiTypedValue>>(env->inputs[1]))
               ->GetUint256();
  return std::make_shared<intx::uint256>(*y >> *x);
}
std::any fEVMSAR(std::shared_ptr<ExecEnv> env) {
  auto x = (std::any_cast<std::shared_ptr<MultiTypedValue>>(env->inputs[0]))
               ->GetUint256();
  auto y = (std::any_cast<std::shared_ptr<MultiTypedValue>>(env->inputs[1]))
               ->GetUint256();
  bool is_neg = static_cast<int64_t>((*y)[3]) < 0;
  auto sign_mask = is_neg ? ~intx::uint256{} : intx::uint256{};
  auto mask_shift = (*x < 256) ? (256 - (*x)[0]) : 0;
  return std::make_shared<intx::uint256>((*y >> *x) |
                                         (sign_mask << mask_shift));
}
// std::any fEVMKeccak256(std::shared_ptr<ExecEnv> env) {
//     auto index =
//     (std::any_cast<std::shared_ptr<MultiTypedValue>>(env->inputs[0]))
//                  ->GetUint256();
//     auto size =
//     (std::any_cast<std::shared_ptr<MultiTypedValue>>(env->inputs[1]))
//                  ->GetUint256();

// }
std::any fSetAddrID(std::shared_ptr<ExecEnv> env) {
  auto addrIDMap = std::any_cast<std::shared_ptr<AddrIDM>>(env->inputs[0]);
  auto keyAddr =
      (std::any_cast<std::shared_ptr<MultiTypedValue>>(env->inputs[1]))
          ->GetAddress();
  auto valueID = *std::any_cast<std::shared_ptr<uint32_t>>(env->inputs[2]);
  if (!addrIDMap->mutable_) {
    auto mCopy = std::map<evmc::address, uint32_t>();
    for (const auto i : addrIDMap->mapping) {
      mCopy[i.first] = i.second;
    }
    mCopy[keyAddr] = valueID;
    auto newIDM = std::make_shared<AddrIDM>();
    newIDM->mapping = mCopy;
    if (env->isProcess) newIDM->mutable_ = true;
    return newIDM;
  } else {
    addrIDMap->mapping[keyAddr] = valueID;
    return addrIDMap;
  }
}
std::any fGetAddrID(std::shared_ptr<ExecEnv> env) {
  auto addrIDMap = std::any_cast<std::shared_ptr<AddrIDM>>(env->inputs[0]);
  auto keyAddr =
      (std::any_cast<std::shared_ptr<MultiTypedValue>>(env->inputs[1]))
          ->GetAddress();
  return std::make_shared<uint32_t>(addrIDMap->mapping[keyAddr]);
}
std::any fGuard(std::shared_ptr<ExecEnv> env) { return env->inputs[0]; }
std::any fGetStateValueID(std::shared_ptr<ExecEnv> env) {
  auto stateValueIDMap =
      std::any_cast<std::shared_ptr<StateIDM>>(env->inputs[0]);
  auto keyHash =
      (std::any_cast<std::shared_ptr<MultiTypedValue>>(env->inputs[1]))
          ->GetHash();
  return std::make_shared<uint32_t>(stateValueIDMap->mapping[keyHash]);
}
std::any fSetStateValueID(std::shared_ptr<ExecEnv> env) {
  auto stateValueIDMap =
      std::any_cast<std::shared_ptr<StateIDM>>(env->inputs[0]);
  auto keyHash =
      (std::any_cast<std::shared_ptr<MultiTypedValue>>(env->inputs[1]))
          ->GetHash();
  auto valueID = *std::any_cast<std::shared_ptr<uint32_t>>(env->inputs[2]);
  if (!stateValueIDMap->mutable_) {
    auto mCopy = std::map<evmc::bytes32, uint32_t>();
    for (const auto i : stateValueIDMap->mapping) {
      mCopy[i.first] = i.second;
    }
    mCopy[keyHash] = valueID;
    auto idM = std::make_shared<StateIDM>();
    idM->mapping = mCopy;
    if (env->isProcess) {
      idM->mutable_ = true;
    }
    return idM;
  } else {
    stateValueIDMap->mapping[keyHash] = valueID;
    return stateValueIDMap;
  }
}
std::any fGetBlockHashNumID(std::shared_ptr<ExecEnv> env) {
  auto bHNIDMap =
      std::any_cast<std::shared_ptr<BlockHashNumIDM>>(env->inputs[0]);
  auto num = std::any_cast<std::shared_ptr<intx::uint256>>(env->inputs[1]);
  auto numUint64 = (*num)[0];
  return bHNIDMap->mapping[numUint64];
}
std::any fSetBlockHashNumID(std::shared_ptr<ExecEnv> env) {
  auto bHNIDMap =
      std::any_cast<std::shared_ptr<BlockHashNumIDM>>(env->inputs[0]);
  auto num = std::any_cast<std::shared_ptr<intx::uint256>>(env->inputs[1]);
  auto numUint64 = (*num)[0];
  auto valueID = *std::any_cast<std::shared_ptr<uint32_t>>(env->inputs[2]);
  if (!bHNIDMap->mutable_) {
    auto mCopy = std::map<uint64_t, uint32_t>();
    for (const auto i : bHNIDMap->mapping) {
      mCopy[i.first] = i.second;
    }
    mCopy[numUint64] = valueID;
    auto newIDM = std::make_shared<BlockHashNumIDM>();
    newIDM->mapping = mCopy;
    if (env->isProcess) {
      newIDM->mutable_ = true;
    }
    return newIDM;
  } else {
    bHNIDMap->mapping[numUint64] = valueID;
    return bHNIDMap;
  }
}

std::any fGetDataUint256(std::shared_ptr<ExecEnv> env) {
  auto input_data = *std::any_cast<std::shared_ptr<uint8_t*>>(env->inputs[0]);
  auto var = std::any_cast<std::shared_ptr<MultiTypedValue>>(env->inputs[1]);
  auto index = (*(var->GetUint256()))[0];
  auto ret = std::make_shared<intx::uint256>(0);
  uint8_t data[32] = {};
  // if (input_data.length() >= index) {
  if (1) {
    ret.reset();
    auto begin = static_cast<size_t>(index);
    std::cout << "begin: " << std::to_string(begin) << std::endl;
    // auto end = std::min(begin + 32, input_data);

    for (size_t i = 0; i < 32; i++) {
      data[i] = input_data[begin + i];
    }
  }
  ret = std::make_shared<intx::uint256>(intx::be::load<intx::uint256>(data));

  std::cout << "fGetDataUint256: " << to_string(*ret) << std::endl;
  return ret;
}
std::any fLenByteArray(std::shared_ptr<ExecEnv> env) {
  // PASS
  return std::make_shared<intx::uint256>(0);
}
// std::any fConcatBytes(std::shared_ptr<ExecEnv> env) {
//   auto array_len =
//   std::any_cast<std::shared_ptr<MultiTypedValue>>(env->inputs[0])->Int64();
//   if (int64_t(env->inputs.size() - 1) % 3 != 0) {
//     std::cout << "Error: Wrong number of mem cells." << std::endl;
//     exit(-1);
//   }

// }

}  // namespace silkworm