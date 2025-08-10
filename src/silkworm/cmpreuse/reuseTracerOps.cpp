#include "reuseTracerOps.hpp"

#include "silkworm/cmpreuse/reuseTracerOpFuncs.hpp"

namespace silkworm {
std::shared_ptr<OpDef> OP_LoadBalance =
    OpDef::NewLoadOpDef(fLoad, "Balance", "LoadBlance");
std::shared_ptr<OpDef> OP_LoadNonce =
    OpDef::NewLoadOpDef(fLoad, "Nonce", "LoadNonce");
std::shared_ptr<OpDef> OP_LoadExist =
    OpDef::NewLoadOpDef(fLoad, "Exist", "LoadExist");
std::shared_ptr<OpDef> OP_LoadEmpty =
    OpDef::NewLoadOpDef(fLoad, "Empty", "LoadEmpty");
std::shared_ptr<OpDef> OP_LoadCodeHash =
    OpDef::NewLoadOpDef(fLoad, "CodeHash", "LoadCodeHash");
std::shared_ptr<OpDef> OP_LoadCodeSize =
    OpDef::NewLoadOpDef(fLoad, "CodeSize", "LoadCodeSize");
std::shared_ptr<OpDef> OP_LoadCode =
    OpDef::NewLoadOpDef(fLoad, "Code", "LodeCode");
std::shared_ptr<OpDef> OP_LoadState =
    OpDef::NewLoadOpDef(fLoad, "State", "LoadState");
std::shared_ptr<OpDef> OP_LoadCommittedState =
    OpDef::NewLoadOpDef(fLoad, "CommittedState", "LoadCommitedState");

std::shared_ptr<OpDef> OP_StoreBalance =
    OpDef::NewStoreOpDef(fStore, "Balance", "StoreBalance");
std::shared_ptr<OpDef> OP_StoreNonce =
    OpDef::NewStoreOpDef(fStore, "Nonce", "StoreNonce");
std::shared_ptr<OpDef> OP_StoreCode =
    OpDef::NewStoreOpDef(fStore, "Code", "StoreCode");
std::shared_ptr<OpDef> OP_StoreState =
    OpDef::NewStoreOpDef(fStore, "State", "StoreState");
std::shared_ptr<OpDef> OP_StoreSuicide =
    OpDef::NewStoreOpDef(fStore, "Suicide", "StoreSuicide");
std::shared_ptr<OpDef> OP_StoreLog =
    OpDef::NewStoreOpDef(fStore, "Log", "StoreLog");
std::shared_ptr<OpDef> OP_StoreEmpty =
    OpDef::NewStoreOpDef(fStore, "Empty", "StoreEmpty");
std::shared_ptr<OpDef> OP_StoreExist =
    OpDef::NewStoreOpDef(fStore, "Exist", "StoreExist");
std::shared_ptr<OpDef> OP_StoreCodeHash =
    OpDef::NewStoreOpDef(fStore, "CodeHash", "StoreCodeHash");
std::shared_ptr<OpDef> OP_StoreCodeSize =
    OpDef::NewStoreOpDef(fStore, "CodeSize", "StoreCodeSize");
std::shared_ptr<OpDef> OP_StoreGasUsed =
    OpDef::NewStoreOpDef(fStore, "GasUsed", "StoreGasUsed");
std::shared_ptr<OpDef> OP_StoreFailed =
    OpDef::NewStoreOpDef(fStore, "Failed", "StoreFailed");

std::shared_ptr<OpDef> OP_ReadBlockHash =
    OpDef::NewReadOpDef(fRead, "BlockHash", "ReadBlockHash");
std::shared_ptr<OpDef> OP_ReadCoinbase =
    OpDef::NewReadOpDef(fRead, "Coinbase", "ReadCoinBase");
std::shared_ptr<OpDef> OP_ReadTimestamp =
    OpDef::NewReadOpDef(fRead, "Timestamp", "ReadTimestamp");
std::shared_ptr<OpDef> OP_ReadBlockNumber =
    OpDef::NewReadOpDef(fRead, "Number", "ReadBlockNumber");
std::shared_ptr<OpDef> OP_ReadDifficulty =
    OpDef::NewReadOpDef(fRead, "Difficulty", "ReadDifficulty");
std::shared_ptr<OpDef> OP_ReadGasLimit =
    OpDef::NewReadOpDef(fRead, "GasLimit", "ReadGasLimit");

std::shared_ptr<OpDef> OP_SubUint256 =
    OpDef::NewSimpleOpDef(fSubUint256, "SubUint256");
std::shared_ptr<OpDef> OP_AddUint256 =
    OpDef::NewSimpleOpDef(fAddUint256, "AddUint256");

std::shared_ptr<OpDef> OP_EqualUint256 =
    OpDef::NewSimpleOpDef(fEqualUint256, "EqualUint256");
std::shared_ptr<OpDef> OP_GEUint256 =
    OpDef::NewSimpleOpDef(fGEUint256, "GEUint256");
std::shared_ptr<OpDef> OP_BitLenUint256 =
    OpDef::NewSimpleOpDef(fBitLenUint256, "BitLenUint256");
std::shared_ptr<OpDef> OP_CropUint256Address =
    OpDef::NewSimpleOpDef(fCropUint256Address, "CropUint256Address");
std::shared_ptr<OpDef> OP_ByteArrayToUint256 =
    OpDef::NewSimpleOpDef(fByteArrayToUint256, "ByteArrayToUint256");
std::shared_ptr<OpDef> OP_Uint256To32Bytes =
    OpDef::NewSimpleOpDef(fUint256To32Bytes, "Uint256to32Bytes");
std::shared_ptr<OpDef> OP_U256Uint256 =
    OpDef::NewSimpleOpDef(fU256Uint256, "U256Uint256");

std::shared_ptr<OpDef> OP_LowestByteUint256 =
    OpDef::NewSimpleOpDef(fLowestByteUint256, "LowestByteUint256");

std::shared_ptr<OpDef> OP_EVMAdd = OpDef::NewSimpleOpDef(fEVMAdd, "EVMAdd");
std::shared_ptr<OpDef> OP_EVMSub = OpDef::NewSimpleOpDef(fEVMSub, "EVMSub");
std::shared_ptr<OpDef> OP_EVMMul = OpDef::NewSimpleOpDef(fEVMMul, "EVMMul");
std::shared_ptr<OpDef> OP_EVMDiv = OpDef::NewSimpleOpDef(fEVMDiv, "EVMDiv");
std::shared_ptr<OpDef> OP_EVMSdiv = OpDef::NewSimpleOpDef(fEVMSdiv, "EVMSdiv");
std::shared_ptr<OpDef> OP_EVMMod = OpDef::NewSimpleOpDef(fEVMMod, "EVMMod");
std::shared_ptr<OpDef> OP_EVMSmod = OpDef::NewSimpleOpDef(fEVMSmod, "EVMSmod");
std::shared_ptr<OpDef> OP_EVMExp = OpDef::NewSimpleOpDef(fEVMExp, "EVMExp");
std::shared_ptr<OpDef> OP_EVMSignExtend =
    OpDef::NewSimpleOpDef(fEVMSignExtend, "EVMSignExtend");
std::shared_ptr<OpDef> OP_EVMNot = OpDef::NewSimpleOpDef(fEVMNot, "EVMNot");
std::shared_ptr<OpDef> OP_EVMLt = OpDef::NewSimpleOpDef(fEVMLt, "EVMLt");
std::shared_ptr<OpDef> OP_EVMGt = OpDef::NewSimpleOpDef(fEVMGt, "EMVGt");
std::shared_ptr<OpDef> OP_EVMSlt = OpDef::NewSimpleOpDef(fEVMSlt, "EVMSlt");
std::shared_ptr<OpDef> OP_EVMSgt = OpDef::NewSimpleOpDef(fEVMSgt, "EVMSgt");
std::shared_ptr<OpDef> OP_EVMEq = OpDef::NewSimpleOpDef(fEVMEq, "EVMEq");
std::shared_ptr<OpDef> OP_EVMIszero =
    OpDef::NewSimpleOpDef(fEVMIszero, "EVMIszero");
std::shared_ptr<OpDef> OP_EVMAnd = OpDef::NewSimpleOpDef(fEVMAnd, "EVMAnd");
std::shared_ptr<OpDef> OP_EVMOr = OpDef::NewSimpleOpDef(fEVMOr, "EVMOr");
std::shared_ptr<OpDef> OP_EVMXor = OpDef::NewSimpleOpDef(fEVMXor, "EVMXor");
std::shared_ptr<OpDef> OP_EVMByte = OpDef::NewSimpleOpDef(fEVMByte, "EVMByte");
std::shared_ptr<OpDef> OP_EVMAddmod =
    OpDef::NewSimpleOpDef(fEVMAddmod, "EVMAddmod");
std::shared_ptr<OpDef> OP_EVMMulmod =
    OpDef::NewSimpleOpDef(fEVMMulmod, "EVMMulmod");
std::shared_ptr<OpDef> OP_EVMSHL = OpDef::NewSimpleOpDef(fEVMSHL, "EVMSHL");
std::shared_ptr<OpDef> OP_EVMSHR = OpDef::NewSimpleOpDef(fEVMSHR, "EVMSHR");
std::shared_ptr<OpDef> OP_EVMSAR = OpDef::NewSimpleOpDef(fEVMSAR, "EVMSAR");
std::shared_ptr<OpDef> OP_IszeroUint256 =
    OpDef::NewSimpleOpDef(fIszeroUint256, "IszeroUint256");

// std::shared_ptr<OpDef> OP_LessInt = OpDef::NewSimpleOpDef(fLessINT,
// "LessINT"); std::shared_ptr<OpDef> OP_EqualGeneric =
//     OpDef::NewSimpleOpDef(fEqualGeneric, "EqualGeneric");

// std::shared_ptr<OpDef> OP_AddUint64 =
//     OpDef::NewSimpleOpDef(fAddUint64, "AddUint64");

// std::shared_ptr<OpDef> OP_ConcatBytes =
//     OpDef::NewSimpleOpDef(fConcatBytes, "ConcatBytes");
// std::shared_ptr<OpDef> OP_GetDataUint256 =
//     OpDef::NewSimpleOpDef(fGetDataUint256, "GetDataUint256");
std::shared_ptr<OpDef> OP_GetDataUint256 =
    OpDef::NewGetDataUint256OpDef(fGetDataUint256, "GetDataUint256");
std::shared_ptr<OpDef> OP_LenByteArray =
    OpDef::NewSimpleOpDef(fLenByteArray, "LenByteArray");
// std::shared_ptr<OpDef> OP_SliceByteArray =
//     OpDef::NewSimpleOpDef(fSliceByteArray, "SliceByteArray");
std::shared_ptr<OpDef> OP_Sha3 = OpDef::NewSimpleOpDef(fSha3, "Sha3");
// std::shared_ptr<OpDef> OP_CreateAddress =
//     OpDef::NewSimpleOpDef(fCreateAddress, "CreateAddress");
// std::shared_ptr<OpDef> OP_CreateAddress2 =
//     OpDef::NewSimpleOpDef(fCreateAddress2, "CreateAddress2");
// std::shared_ptr<OpDef> OP_RunPrecompiled =
//     OpDef::NewSimpleOpDef(fRunPrecompiled, "RunPrecompiled");
// std::shared_ptr<OpDef> OP_IsPrecompiled =
//     OpDef::NewSimpleOpDef(fIsPrecompiled, "IsPrecompiled");
// std::shared_ptr<OpDef> OP_ArrayBoundCheck =
//     OpDef::NewSimpleOpDef(fArrayBoundCheck, "ArrayBoundCheck");

std::shared_ptr<OpDef> OP_SetStateValueID =
    OpDef::NewSimpleOpDef(fSetStateValueID, "SetStateValueID");
std::shared_ptr<OpDef> OP_GetStateValueID =
    OpDef::NewSimpleOpDef(fGetStateValueID, "GetStateValueID");

std::shared_ptr<OpDef> OP_SetAddrID =
    OpDef::NewSimpleOpDef(fSetAddrID, "SetAddrID");
std::shared_ptr<OpDef> OP_GetAddrID =
    OpDef::NewSimpleOpDef(fGetAddrID, "GetAddrID");

std::shared_ptr<OpDef> OP_SetBlockHashNumID =
    OpDef::NewSimpleOpDef(fSetBlockHashNumID, "SetBlockHashNumID");
std::shared_ptr<OpDef> OP_GetBlockHashNumID =
    OpDef::NewSimpleOpDef(fGetBlockHashNumID, "GetBlockHashNumID");

// std::shared_ptr<OpDef> OP_AssignGeneric =
//     OpDef::NewSimpleOpDef(fAssignGeneric, "AssignGeneric");
std::shared_ptr<OpDef> OP_Guard = OpDef::NewGuardOpDef(fGuard, "Guard");

}  // namespace silkworm