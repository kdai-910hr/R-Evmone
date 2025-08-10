#pragma once
#include <ethash/keccak.hpp>
#include <memory>

#include "reuseTracerOpFuncs.hpp"
#include "reuseTracerOps.hpp"
#include "reuseTracerTypes.hpp"
namespace silkworm {
struct ExecEnv;
struct MultiTypedValue;

std::any fLoad(std::shared_ptr<ExecEnv> env);
std::any fStore(std::shared_ptr<ExecEnv> env);
std::any fRead(std::shared_ptr<ExecEnv> env);
std::any fEqualUint256(std::shared_ptr<ExecEnv> env);
std::any fGEUint256(std::shared_ptr<ExecEnv> env);
std::any fSubUint256(std::shared_ptr<ExecEnv> env);
std::any fAddUint256(std::shared_ptr<ExecEnv> env);
std::any fMulUint256(std::shared_ptr<ExecEnv> env);
std::any fDivUint256(std::shared_ptr<ExecEnv> env);
std::any fLowestByteUint256(std::shared_ptr<ExecEnv> env);
std::any fCropUint256Address(std::shared_ptr<ExecEnv> env);
std::any fByteArrayToUint256(std::shared_ptr<ExecEnv> env);
std::any fUint256To32Bytes(std::shared_ptr<ExecEnv> env);
std::any fU256Uint256(std::shared_ptr<ExecEnv> env);
std::any fBitLenUint256(std::shared_ptr<ExecEnv> env);
std::any fEVMAdd(std::shared_ptr<ExecEnv> env);
std::any fEVMSub(std::shared_ptr<ExecEnv> env);
std::any fEVMMul(std::shared_ptr<ExecEnv> env);
std::any fEVMDiv(std::shared_ptr<ExecEnv> env);
std::any fEVMSdiv(std::shared_ptr<ExecEnv> env);
std::any fEVMMod(std::shared_ptr<ExecEnv> env);
std::any fEVMSmod(std::shared_ptr<ExecEnv> env);
std::any fEVMExp(std::shared_ptr<ExecEnv> env);
std::any fEVMSignExtend(std::shared_ptr<ExecEnv> env);
std::any fEVMNot(std::shared_ptr<ExecEnv> env);
std::any fEVMLt(std::shared_ptr<ExecEnv> env);
std::any fEVMGt(std::shared_ptr<ExecEnv> env);
std::any fEVMSlt(std::shared_ptr<ExecEnv> env);
std::any fEVMSgt(std::shared_ptr<ExecEnv> env);
std::any fEVMEq(std::shared_ptr<ExecEnv> env);
std::any fEVMIszero(std::shared_ptr<ExecEnv> env);
std::any fEVMAnd(std::shared_ptr<ExecEnv> env);
std::any fEVMOr(std::shared_ptr<ExecEnv> env);
std::any fEVMXor(std::shared_ptr<ExecEnv> env);
std::any fEVMByte(std::shared_ptr<ExecEnv> env);
std::any fEVMAddmod(std::shared_ptr<ExecEnv> env);
std::any fEVMMulmod(std::shared_ptr<ExecEnv> env);
std::any fEVMSHL(std::shared_ptr<ExecEnv> env);
std::any fEVMSHR(std::shared_ptr<ExecEnv> env);
std::any fEVMSAR(std::shared_ptr<ExecEnv> env);

std::any fSetAddrID(std::shared_ptr<ExecEnv> env);
std::any fGetAddrID(std::shared_ptr<ExecEnv> env);
std::any fGuard(std::shared_ptr<ExecEnv> env);
std::any fGetStateValueID(std::shared_ptr<ExecEnv> env);
std::any fSetStateValueID(std::shared_ptr<ExecEnv> env);
std::any fGetBlockHashNumID(std::shared_ptr<ExecEnv> env);
std::any fSetBlockHashNumID(std::shared_ptr<ExecEnv> env);
std::any fSha3(std::shared_ptr<ExecEnv> env);

std::any fGetDataUint256(std::shared_ptr<ExecEnv> env);
std::any fLenByteArray(std::shared_ptr<ExecEnv> env);
std::any fIszeroUint256(std::shared_ptr<ExecEnv> env);

extern std::shared_ptr<intx::uint256> uint256_0;
extern std::shared_ptr<intx::uint256> uint256_1;
extern std::shared_ptr<intx::uint256> uint256_31;
extern std::shared_ptr<intx::uint256> uint256_255;

}  // namespace silkworm