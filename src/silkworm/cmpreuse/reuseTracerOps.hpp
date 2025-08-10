#pragma once
#include "reuseTracerOpFuncs.hpp"
#include "reuseTracerTypes.hpp"

namespace silkworm {
struct OpDef;
// std::any fLoad(std::shared_ptr<ExecEnv> env);
// std::any fStore(std::shared_ptr<ExecEnv> env);
// std::any fRead(std::shared_ptr<ExecEnv> env);
// // NewOpDef
extern std::shared_ptr<OpDef> OP_LoadBalance;
extern std::shared_ptr<OpDef> OP_LoadNonce;
extern std::shared_ptr<OpDef> OP_LoadExist;
extern std::shared_ptr<OpDef> OP_LoadEmpty;
extern std::shared_ptr<OpDef> OP_LoadCodeHash;
extern std::shared_ptr<OpDef> OP_LoadCodeSize;
extern std::shared_ptr<OpDef> OP_LoadCode;
extern std::shared_ptr<OpDef> OP_LoadState;
extern std::shared_ptr<OpDef> OP_LoadCommittedState;

extern std::shared_ptr<OpDef> OP_StoreBalance;
extern std::shared_ptr<OpDef> OP_StoreNonce;
extern std::shared_ptr<OpDef> OP_StoreCode;
extern std::shared_ptr<OpDef> OP_StoreState;
extern std::shared_ptr<OpDef> OP_StoreSuicide;
extern std::shared_ptr<OpDef> OP_StoreLog;
extern std::shared_ptr<OpDef> OP_StoreEmpty;
extern std::shared_ptr<OpDef> OP_StoreExist;
extern std::shared_ptr<OpDef> OP_StoreCodeHash;
extern std::shared_ptr<OpDef> OP_StoreCodeSize;
extern std::shared_ptr<OpDef> OP_StoreGasUsed;
extern std::shared_ptr<OpDef> OP_StoreFailed;

extern std::shared_ptr<OpDef> OP_ReadBlockHash;
extern std::shared_ptr<OpDef> OP_ReadCoinbase;
extern std::shared_ptr<OpDef> OP_ReadTimestamp;
extern std::shared_ptr<OpDef> OP_ReadBlockNumber;
extern std::shared_ptr<OpDef> OP_ReadDifficulty;
extern std::shared_ptr<OpDef> OP_ReadGasLimit;

extern std::shared_ptr<OpDef> OP_SubUint256;
extern std::shared_ptr<OpDef> OP_AddUint256;
// extern std::shared_ptr<OpDef> OP_MulUint256;
// extern std::shared_ptr<OpDef> OP_DivUint256;
// extern std::shared_ptr<OpDef> OP_CmpUint256;
extern std::shared_ptr<OpDef> OP_EqualUint256;
extern std::shared_ptr<OpDef> OP_GEUint256;
extern std::shared_ptr<OpDef> OP_BitLenUint256;
extern std::shared_ptr<OpDef> OP_CropUint256Address;
extern std::shared_ptr<OpDef> OP_ByteArrayToUint256;
extern std::shared_ptr<OpDef> OP_Uint256To32Bytes;
extern std::shared_ptr<OpDef> OP_U256Uint256;

extern std::shared_ptr<OpDef> OP_LowestByteUint256;

extern std::shared_ptr<OpDef> OP_EVMAdd;
extern std::shared_ptr<OpDef> OP_EVMSub;
extern std::shared_ptr<OpDef> OP_EVMMul;
extern std::shared_ptr<OpDef> OP_EVMDiv;
extern std::shared_ptr<OpDef> OP_EVMSdiv;
extern std::shared_ptr<OpDef> OP_EVMMod;
extern std::shared_ptr<OpDef> OP_EVMSmod;
extern std::shared_ptr<OpDef> OP_EVMExp;
extern std::shared_ptr<OpDef> OP_EVMSignExtend;
extern std::shared_ptr<OpDef> OP_EVMNot;
extern std::shared_ptr<OpDef> OP_EVMLt;
extern std::shared_ptr<OpDef> OP_EVMGt;
extern std::shared_ptr<OpDef> OP_EVMSlt;
extern std::shared_ptr<OpDef> OP_EVMSgt;
extern std::shared_ptr<OpDef> OP_EVMEq;
extern std::shared_ptr<OpDef> OP_EVMIszero;
extern std::shared_ptr<OpDef> OP_EVMAnd;
extern std::shared_ptr<OpDef> OP_EVMOr;
extern std::shared_ptr<OpDef> OP_EVMXor;
extern std::shared_ptr<OpDef> OP_EVMByte;
extern std::shared_ptr<OpDef> OP_EVMAddmod;
extern std::shared_ptr<OpDef> OP_EVMMulmod;
extern std::shared_ptr<OpDef> OP_EVMSHL;
extern std::shared_ptr<OpDef> OP_EVMSHR;
extern std::shared_ptr<OpDef> OP_EVMSAR;
extern std::shared_ptr<OpDef> OP_IszeroUint256;

// std::shared_ptr<OpDef> OP_LessInt = NewSimpleOpDef(fLessINT, "LessINT");
// std::shared_ptr<OpDef> OP_EqualGeneric =
//     NewSimpleOpDef(fEqualGeneric, "EqualGeneric");

// std::shared_ptr<OpDef> OP_AddUint64 = NewSimpleOpDef(fAddUint64,
// "AddUint64");

// std::shared_ptr<OpDef> OP_ConcatBytes =
//     NewSimpleOpDef(fConcatBytes, "ConcatBytes");
extern std::shared_ptr<OpDef> OP_GetDataUint256;
extern std::shared_ptr<OpDef> OP_LenByteArray;
// std::shared_ptr<OpDef> OP_SliceByteArray =
//     NewSimpleOpDef(fSliceByteArray, "SliceByteArray");
extern std::shared_ptr<OpDef> OP_Sha3;
extern std::shared_ptr<OpDef> OP_MLoad;
// std::shared_ptr<OpDef> OP_CreateAddress =
//     NewSimpleOpDef(fCreateAddress, "CreateAddress");
// std::shared_ptr<OpDef> OP_CreateAddress2 =
//     NewSimpleOpDef(fCreateAddress2, "CreateAddress2");
// std::shared_ptr<OpDef> OP_RunPrecompiled =
//     NewSimpleOpDef(fRunPrecompiled, "RunPrecompiled");
// std::shared_ptr<OpDef> OP_IsPrecompiled =
//     NewSimpleOpDef(fIsPrecompiled, "IsPrecompiled");
// std::shared_ptr<OpDef> OP_ArrayBoundCheck =
//     NewSimpleOpDef(fArrayBoundCheck, "ArrayBoundCheck");

extern std::shared_ptr<OpDef> OP_SetStateValueID;
extern std::shared_ptr<OpDef> OP_GetStateValueID;

extern std::shared_ptr<OpDef> OP_SetAddrID;
extern std::shared_ptr<OpDef> OP_GetAddrID;

extern std::shared_ptr<OpDef> OP_SetBlockHashNumID;
extern std::shared_ptr<OpDef> OP_GetBlockHashNumID;

// std::shared_ptr<OpDef> OP_AssignGeneric =
//     NewSimpleOpDef(fAssignGeneric, "AssignGeneric");
extern std::shared_ptr<OpDef> OP_Guard;

}  // namespace silkworm