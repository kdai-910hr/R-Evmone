#include <any>
#include <cstdint>
#include <evmone/execution_state.hpp>
#include <iostream>
#include <map>
#include <memory>
#include <random>
#include <silkworm/chain/protocol_param.hpp>
#include <silkworm/cmpreuse/reuseTracer.hpp>
#include <silkworm/common/test_util.hpp>
#include <silkworm/common/util.hpp>
#include <silkworm/execution/address.hpp>
#include <silkworm/execution/evm.hpp>
#include <silkworm/state/in_memory_state.hpp>
#include <silkworm/state/intra_block_state.hpp>
#include <vector>

#include "silkworm/cmpreuse/cmptypes/tracerTypes.hpp"
#include "silkworm/cmpreuse/reuseTracerTypes.hpp"
#include "silkworm/common/base.hpp"

// for simple test
void deploy_contract(silkworm::IntraBlockState &state,
                     const evmc::address &contract);
void exec_tx(const silkworm::Block &block, silkworm::IntraBlockState &state,
             const evmc::address &contract, const evmc::address &caller,
             silkworm::ReuseTracer &tracer);
void test_vm();
void test_type(std::any a);

int main() {
  test_vm();
  return 0;
}

std::string P(std::any val) {
  auto type_name = val.type().name();
  if (strcmp(type_name, "St10shared_ptrIN4intx4uintILj256EEEE") ==
      0) {  // std::shared_ptr<intx::uint256>
    std::cout << "Error: Should not see big int directly!" << std::endl;
    exit(-1);
  } else if (strcmp(type_name,
                    "St10shared_ptrINSt7__cxx1112basic_"
                    "stringIhSt11char_traitsIhESaIhEEEE") ==
             0)  // std::shared_ptr<silkworm::Bytes>
    return std::string(
        (char *)((*std::any_cast<std::shared_ptr<silkworm::Bytes>>(val))
                     .data()));
  else if (strcmp(type_name,
                  "St10shared_ptrINSt7__cxx1112basic_"
                  "stringIcSt11char_traitsIcESaIcEEEE") ==
           0)  // std::shared_ptr<std::string>
    return *std::any_cast<std::shared_ptr<std::string>>(val);
  else if (strcmp(type_name,
                  "NSt7__cxx1112basic_stringIcSt11char_traitsIcESaIcEEE") ==
           0)  // std::string
    return std::any_cast<std::string>(val);
  else if (strcmp(type_name,
                  "St10shared_ptrIN8silkworm15MultiTypedValueEE") ==
           0)  // std::shared_ptr<MultiTypedValue>
    return std::any_cast<std::shared_ptr<silkworm::MultiTypedValue>>(val)
        ->GetCacheKey();
  else if (strcmp(type_name, "St10shared_ptrIbE") ==
           0)  // std::shared_ptr<bool>
    return (*std::any_cast<std::shared_ptr<bool>>(val)) ? std::string("true")
                                                        : std::string("false");
  else if (strcmp(type_name, "St10shared_ptrIlE") ==
           0)  // std::shared_ptr<int64_t>
    return std::to_string(*std::any_cast<std::shared_ptr<int64_t>>(val));
  // else if (strcmp(type_name,
  // "St10shared_ptrISt17basic_string_viewIhSt11char_"
  //                            "traitsIhEEE") == 0) {  //
  //                            std::shared_ptr<evmont::bytes_view>
  //     auto val_ = *std::any_cast<std::shared_ptr<evmone::bytes_view>>(val);
  //     return decode_(val_, rev);
  // }
  else {
    std::cout << type_name << std::endl;
    return "Failed to print.";
  }
}

void test_type(std::any a) { std::cout << a.type().name() << std::endl; }

void test_vm() {
  // no impl statepool
  // init statedb/address/block
  // std::cout << "pid = " << getpid() << std::endl;
  silkworm::InMemoryState db;
  silkworm::IntraBlockState state{db};
  using evmc::operator""_address;
  evmc::address caller{0x8e4d1ea201b908ab5e1f5a1c3f9f1b4f6c1e9cf1_address};
  evmc::address contract{0x3589d05a1ec4af9f65b0e5554e645707775ee43c_address};
  deploy_contract(state, contract);
  auto cmpreuse = std::make_shared<silkworm::Cmpreuse>();
  silkworm::Block block{};
  block.header.number = 1;

  size_t run_num{2};
  for (size_t i = 0; i < run_num; ++i) {
    // silkworm::InMemoryState db;
    // silkworm::IntraBlockState state{db};
    // using evmc::operator""_address;
    // evmc::address caller{0x8e4d1ea201b908ab5e1f5a1c3f9f1b4f6c1e9cf1_address};
    // evmc::address
    // contract{0x3589d05a1ec4af9f65b0e5554e645707775ee43c_address};
    // deploy_contract(state, contract);

    // silkworm::Block block{};
    // block.header.number = 1;
    // silkworm::ReuseTracer tracer1(state, block.header);
    // state_pool
    // ObjectPool<EvmoneExecutionState> state_pool;
    silkworm::ReuseTracer tracer1(state, block.header, cmpreuse);
    auto start_time{std::chrono::steady_clock::now()};
    auto tx_start_time{std::chrono::steady_clock::now()};
    exec_tx(block, state, contract, caller, tracer1);
    auto tx_end_time{std::chrono::steady_clock::now()};
    std::cout << "tx" << i << ":"
              << std::chrono::duration_cast<std::chrono::nanoseconds>(
                     tx_end_time - tx_start_time)
                     .count()
              << " ns" << std::endl;
    std::cout << "\n-----------------------------------------------------------"
                 "---------\n"
              << std::endl;
  }
  // auto end_time {std::chrono::steady_clock::now()};
  // auto cost_time
  // {std::chrono::duration_cast<std::chrono::nanoseconds>(end_time-start_time).count()};

  // std::cout << "cost time: " << cost_time << " ns" << std::endl;
  // std::cout<< "tps: " << run_num / (cost_time / 1e9 )  << std::endl;

  // std::cout<<"succ"<<std::endl;
}

void deploy_contract(silkworm::IntraBlockState &state,
                     const evmc::address &contract) {
  // silkworm::Bytes code{*silkworm::from_hex(
  //     "6080604052600436106049576000357c01000000000000000000000000000000000000"
  //     "00000000000000000000900463ffffffff16806304c402f414604e578063846719e014"
  //     "6082575b600080fd5b348015605957600080fd5b506080600480360381019080803590"
  //     "602001909291908035906020019092919050505060c0565b005b348015608d57600080"
  //     "fd5b5060aa6004803603810190808035906020019092919050505060db565b60405180"
  //     "82815260200191505060405180910390f35b8060008084815260200190815260200160"
  //     "0020819055505050565b60008060008381526020019081526020016000205490509190"
  //     "505600a165627a7a7230582087314b3cb6055ff38ad121ea944aa195314796fd349483"
  //     "8479a6c323ecedb4020029")};
  // silkworm::Bytes code{*silkworm::from_hex(
  //     "608060405234801561001057600080fd5b50600436106100365760003560e01c80631ab0"
  //     "6ee51461003b5780639507d39a14610057575b600080fd5b610055600480360381019061"
  //     "0050919061012e565b610087565b005b610071600480360381019061006c919061016e56"
  //     "5b6100d7565b60405161007e91906101aa565b60405180910390f35b6000806000848152"
  //     "602001908152602001600020549050806000808581526020019081526020016000205461"
  //     "00bc91906101f4565b60008085815260200190815260200160002081905550505050565b"
  //     "6000806000838152602001908152602001600020549050919050565b600080fd5b600081"
  //     "9050919050565b61010b816100f8565b811461011657600080fd5b50565b600081359050"
  //     "61012881610102565b92915050565b60008060408385031215610145576101446100f356"
  //     "5b5b600061015385828601610119565b925050602061016485828601610119565b915050"
  //     "9250929050565b600060208284031215610184576101836100f3565b5b60006101928482"
  //     "8501610119565b91505092915050565b6101a4816100f8565b82525050565b6000602082"
  //     "0190506101bf600083018461019b565b92915050565b7f4e487b71000000000000000000"
  //     "00000000000000000000000000000000000000600052601160045260246000fd5b600061"
  //     "01ff826100f8565b915061020a836100f8565b9250828201905080821115610222576102"
  //     "216101c5565b5b9291505056fea26469706673582212209719a219d92aa7ad891d8a0e5b"
  //     "a578e55c8787f4c3c3b50cc35055663f7fcb2464736f6c63430008120033")};

  silkworm::Bytes code{*silkworm::from_hex(
      "608060405234801561001057600080fd5b50600436106100415760003560e01c80631ab0"
      "6ee5"
      "146100465780639507d39a14610062578063a5843f0814610092575b600080fd5b610060"
      "6004"
      "80360381019061005b919061013b565b6100ae565b005b61007c60048036038101906100"
      "7791"
      "9061017b565b6100c9565b60405161008991906101b7565b60405180910390f35b6100ac"
      "6004"
      "8036038101906100a7919061013b565b6100e5565b005b80600080848152602001908152"
      "6020"
      "01600020819055505050565b600080600083815260200190815260200160002054905091"
      "9050"
      "565b80600080848152602001908152602001600020819055505050565b600080fd5b6000"
      "8190"
      "50919050565b61011881610105565b811461012357600080fd5b50565b60008135905061"
      "0135"
      "8161010f565b92915050565b6000806040838503121561015257610151610100565b5b60"
      "0061"
      "016085828601610126565b925050602061017185828601610126565b9150509250929050"
      "565b"
      "60006020828403121561019157610190610100565b5b600061019f84828501610126565b"
      "9150"
      "5092915050565b6101b181610105565b82525050565b60006020820190506101cc600083"
      "0184"
      "6101a8565b9291505056fea26469706673582212205df84a65ac5aa269801cd3e8e64155"
      "5e52"
      "99aff37e09408fb8c1ccd3fccb636f64736f6c63430008120033")};
  state.set_code(contract, code);
}

void exec_tx(const silkworm::Block &block, silkworm::IntraBlockState &state,
             const evmc::address &contract, const evmc::address &caller,
             silkworm::ReuseTracer &tracer1) {
  // auto tx1_start_time{std::chrono::steady_clock::now()};
  // silkworm::ReuseTracer tracer1(state, block.header);
  silkworm::EVM evm{block, state, silkworm::test::kShanghaiConfig};
  evm.add_tracer(tracer1);
  // set state_pool

  // evm.state_pool = &pool;
  // auto tx1_end_time{std::chrono::steady_clock::now()};
  // std::cout<<"internal 1:
  // "<<std::chrono::duration_cast<std::chrono::nanoseconds>(tx1_end_time-tx1_start_time).count()
  // <<" ns"<<std::endl;

  // random value
  // auto input_str
  // {"04c402f4000000000000000000000000000000000000000000000000000000000000000a0000000000000000000000000000000000000000000000000000000000000014"};

  // std::string input_str{
  //     "04c402f400000000000000000000000000000000000000000000000000000000000000"
  //     "0a000000000000000000000000000000000000000000000000000000000000"};
  std::string input_str{
      "1ab06ee500000000000000000000000000000000000000000000000000000000000000"
      "0a000000000000000000000000000000000000000000000000000000000000"};
  std::random_device rd;
  for (size_t i = 0; i < 4; i++) {
    std::string s = std::to_string(rd() % 10);
    input_str += s;
  }

  silkworm::Bytes input_code{*silkworm::from_hex(input_str)};

  silkworm::Transaction txn{};
  txn.from = caller;
  txn.to = contract;
  txn.data = input_code;

  uint64_t gas{1'000'000};

  state.clear_journal_and_substate();
  // auto tx2_start_time{std::chrono::steady_clock::now()};
  silkworm::CallResult res{evm.execute(txn, gas)};
  // auto tx2_end_time{std::chrono::steady_clock::now()};

  // std::cout<<"internal 2:
  // "<<std::chrono::duration_cast<std::chrono::nanoseconds>(tx2_end_time-tx2_start_time).count()
  // <<" ns"<<std::endl;
  auto sts = tracer1.Statements;
  std::cout << "Receive " << sts.size() << " Statements" << std::endl;
  for (auto s : sts) {
    std::cout << s->op->name << " ---- " << s->op->id << std::endl;
    if (s->output) std::cout << s->output->id << std::endl;
  }
  std::cout << std::endl;
  // for (auto st : sts) {
  //   std::cout << "OP: " << st->op->name << std::endl;
  //   std::cout << "Size of inputs: " << st->inputs.size() << std::endl;
  //   for (auto input : st->inputs) {
  //     std::cout << "Name: " << input->customNamePart << std::endl;
  //     std::cout << "Value: " << P(input->val) << "\n" << std::endl;
  //   }
  //   if (st->output) {
  //     std::cout << "Output:\n"
  //               << st->output->customNamePart << "\n"
  //               << P(st->output->val)
  //               << "\n----  ----  ----  ----  ----  ----\n";
  //   }
  // }
  auto sTrace =
      silkworm::STrace(tracer1.Statements, tracer1.specializationStats);
  auto sState = sTrace.Stats;
  auto rmapping = sTrace.RAlloc;
  auto registerFileSize = sTrace.RegisterFileSize;
  // std::cout << "ssTate size: " << sState.size() << std::endl;
  // std::cout << "rmapping: \n";
  // for (auto i : rmapping) {
  //   std::cout << "Key: " << i.first << "\nValue: " << i.second << std::endl;
  // }
  // std::cout << "registerFileSize: " << registerFileSize << std::endl;
  // std::cout << "Whether if readOP: " << sState[0]->op->isReadOp << std::endl;

  auto rwrecord = sTrace.GenerateRWRecord(state, nullptr);
  std::cout << "Write Size: " << rwrecord->rState.size() << std::endl;
  std::cout << "ReadDetail Size: " << rwrecord->readDetail->readDetailSeq.size()
            << std::endl;
  if (res.status == EVMC_SUCCESS) {
  } else {
    std::cout << "res.status: " << res.status << std::endl;
  }
}

// #include <iostream>

// #include <map>
// #include <vector>

// #include <evmone/execution_state.hpp>

// #include <silkworm/chain/protocol_param.hpp>
// #include <silkworm/common/test_util.hpp>
// #include <silkworm/common/util.hpp>
// #include <silkworm/execution/address.hpp>
// #include <silkworm/execution/evm.hpp>
// #include <silkworm/state/in_memory_state.hpp>
// #include <silkworm/state/intra_block_state.hpp>

// #include <random>

// #include <dcc/benchmark/ycsb/Database.h>
// #include <dcc/common/Zipf.h>
// #include <dcc/core/Coordinator.h>
// #include <dcc/core/Macros.h>

// #include <dcc/benchmark/evm/Database.h>

// // spectrum
// DEFINE_int32(read_write_ratio, 80, "read write ratio");
// DEFINE_int32(read_only_ratio, 0, "read only transaction ratio");
// DEFINE_int32(cross_ratio, 0, "cross partition transaction ratio");
// DEFINE_int32(keys, 200000, "keys in a partition.");
// DEFINE_double(zipf, 0, "skew factor");
// DEFINE_string(skew_pattern, "both", "skew pattern: both, read, write");
// DEFINE_bool(two_partitions, false, "dist transactions access two
// partitions."); DEFINE_bool(pwv_ycsb_star, false, "ycsb keys dependency.");
// DEFINE_bool(global_key_space, false, "ycsb global key space.");

// // for simple test
// // void deploy_contract(silkworm::IntraBlockState& state, const
// evmc::address&
// // contract); void exec_tx(const silkworm::Block& block,
// // silkworm::IntraBlockState& state, const evmc::address& contract, const
// // evmc::address& caller); void test_vm();

// int main(int argc, char *argv[]) {
//     google::InitGoogleLogging(argv[0]);
//     google::InstallFailureSignalHandler();
//     google::ParseCommandLineFlags(&argc, &argv, true);

//     dcc::evm::Context context;
//     SETUP_CONTEXT(context);

//     // if (FLAGS_skew_pattern == "both") {
//     //   context.skewPattern = dcc::ycsb::YCSBSkewPattern::BOTH;
//     // } else if (FLAGS_skew_pattern == "read") {
//     //   context.skewPattern = dcc::ycsb::YCSBSkewPattern::READ;
//     // } else if (FLAGS_skew_pattern == "write") {
//     //   context.skewPattern = dcc::ycsb::YCSBSkewPattern::WRITE;
//     // } else {
//     //   CHECK(false);
//     // }

//     context.readWriteRatio = FLAGS_read_write_ratio;
//     context.readOnlyTransaction = FLAGS_read_only_ratio;
//     context.crossPartitionProbability = FLAGS_cross_ratio;
//     context.keysPerPartition = FLAGS_keys;
//     context.two_partitions = FLAGS_two_partitions;
//     context.pwv_ycsb_star = FLAGS_pwv_ycsb_star;
//     context.global_key_space = FLAGS_global_key_space;

//     if (FLAGS_zipf > 0) {
//         context.isUniform = false;
//         if (context.global_key_space) {
//             dcc::Zipf::globalZipf().init(
//                 context.keysPerPartition * context.partition_num,
//                 FLAGS_zipf);
//         } else {
//             dcc::Zipf::globalZipf().init(context.keysPerPartition,
//             FLAGS_zipf);
//         }
//     }

//     // dcc::ycsb::Database db;
//     // db.initialize(context);

//     dcc::evm::Database db;
//     db.initialize(context);

//     dcc::Coordinator c(FLAGS_id, db, context);
//     c.prepare_tables(FLAGS_id, db, context);
//     LOG(INFO) << "init table finish";
//     c.start();

//     // test_vm();
//     return 0;
// }

// // void test_vm(){
// //     // no impl statepool
// //     // init statedb/address/block
// //     // std::cout << "pid = " << getpid() << std::endl;

// //     size_t run_num{5000000};
// //     // for(size_t i=0; i<run_num; ++i){
// //     InMemoryState db;
// //     IntraBlockState state{db};

// //     evmc::address
// caller{0x8e4d1ea201b908ab5e1f5a1c3f9f1b4f6c1e9cf1_address};
// //     evmc::address
// //     contract{0x3589d05a1ec4af9f65b0e5554e645707775ee43c_address};

// //     deploy_contract(state, contract);

// //     Block block{};
// //     block.header.number = 1;

// //     // state_pool
// //     // ObjectPool<EvmoneExecutionState> state_pool;

// //     auto start_time{std::chrono::steady_clock::now()};
// //     for(size_t i=0; i<run_num; ++i){
// //       // auto tx_start_time{std::chrono::steady_clock::now()};
// //       exec_tx(block, state, contract, caller);
// //       // auto tx_end_time{std::chrono::steady_clock::now()};
// //       // std::cout<<"tx"<<i<<":
// //
// "<<std::chrono::duration_cast<std::chrono::nanoseconds>(tx_end_time-tx_start_time).count()
// //       <<" ns"<<std::endl;
// //     }
// //     auto end_time{std::chrono::steady_clock::now()};
// //     auto
// //
// cost_time{std::chrono::duration_cast<std::chrono::nanoseconds>(end_time-start_time).count()};

// //     std::cout << "cost time: " << cost_time << " ns" << std::endl;
// //     std::cout<< "tps: " << run_num / (cost_time / 1e9 )  << std::endl;

// //     // std::cout<<"succ"<<std::endl;
// // }

// // void deploy_contract(IntraBlockState& state, const evmc::address&
// contract){
// //     Bytes
// //
// code{*from_hex("6080604052600436106049576000357c0100000000000000000000000000000000000000000000000000000000900463ffffffff16806304c402f414604e578063846719e0146082575b600080fd5b348015605957600080fd5b506080600480360381019080803590602001909291908035906020019092919050505060c0565b005b348015608d57600080fd5b5060aa6004803603810190808035906020019092919050505060db565b6040518082815260200191505060405180910390f35b80600080848152602001908152602001600020819055505050565b60008060008381526020019081526020016000205490509190505600a165627a7a7230582087314b3cb6055ff38ad121ea944aa195314796fd3494838479a6c323ecedb4020029")};

// //     state.set_code(contract, code);
// // }

// // void exec_tx(const Block& block, IntraBlockState& state, const
// evmc::address&
// // contract, const evmc::address& caller){
// //     // auto tx1_start_time{std::chrono::steady_clock::now()};
// //     EVM evm{block, state, test::kShanghaiConfig};

// //     // set state_pool

// //     // evm.state_pool = &pool;
// //     // auto tx1_end_time{std::chrono::steady_clock::now()};
// //     // std::cout<<"internal 1:
// //
// "<<std::chrono::duration_cast<std::chrono::nanoseconds>(tx1_end_time-tx1_start_time).count()
// //     <<" ns"<<std::endl;

// //     // random value
// //     // auto input_str
// //
// {"04c402f4000000000000000000000000000000000000000000000000000000000000000a0000000000000000000000000000000000000000000000000000000000000014"};
// //     std::string input_str
// //
// {"04c402f4000000000000000000000000000000000000000000000000000000000000000a000000000000000000000000000000000000000000000000000000000000"};
// //     std::random_device rd;
// //     for(size_t i=0;i<4;i++){
// //         std::string s = std::to_string(rd()%10);
// //         input_str += s;
// //     }

// //     Bytes input_code{*from_hex(input_str)};

// //     Transaction txn{};
// //     txn.from = caller;
// //     txn.to = contract;
// //     txn.data = input_code;

// //     uint64_t gas{1'000'000};

// //     state.clear_journal_and_substate();
// //     // auto tx2_start_time{std::chrono::steady_clock::now()};
// //     CallResult res{evm.execute(txn, gas)};
// //     // auto tx2_end_time{std::chrono::steady_clock::now()};

// //     // std::cout<<"internal 2:
// //
// "<<std::chrono::duration_cast<std::chrono::nanoseconds>(tx2_end_time-tx2_start_time).count()
// //     <<" ns"<<std::endl;

// //     if(res.status == EVMC_SUCCESS){

// //     }else{
// //        std::cout << "res.status:" << res.status << std::endl;
// //     }
// // }