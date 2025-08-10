#include <any>
#include <cstdint>
#include <evmone/execution_state.hpp>
#include <iostream>
#include <map>
#include <memory>
#include <random>
#include <silkworm/chain/protocol_param.hpp>
#include <silkworm/common/test_util.hpp>
#include <silkworm/common/util.hpp>
#include <silkworm/execution/address.hpp>
#include <silkworm/execution/evm.hpp>
#include <silkworm/state/in_memory_state.hpp>
#include <silkworm/state/intra_block_state.hpp>
#include <vector>

#include "silkworm/common/base.hpp"

// for simple test
void deploy_contract(silkworm::IntraBlockState &state,
                     const evmc::address &contract);
void exec_tx(const silkworm::Block &block, silkworm::IntraBlockState &state,
             const evmc::address &contract, const evmc::address &caller);
void test_vm();

int main() {
  test_vm();
  return 0;
}

void test_vm() {
  silkworm::InMemoryState db;
  silkworm::IntraBlockState state{db};
  using evmc::operator""_address;
  evmc::address caller{0x8e4d1ea201b908ab5e1f5a1c3f9f1b4f6c1e9cf1_address};
  evmc::address contract{0x3589d05a1ec4af9f65b0e5554e645707775ee43c_address};
  deploy_contract(state, contract);
  silkworm::Block block{};
  block.header.number = 1;

  size_t run_num{1};
  for (size_t i = 0; i < run_num; ++i) {
    // auto start_time{std::chrono::steady_clock::now()};
    // auto tx_start_time{std::chrono::steady_clock::now()};
    exec_tx(block, state, contract, caller);
    auto tx_end_time{std::chrono::steady_clock::now()};

  }
}

void deploy_contract(silkworm::IntraBlockState &state,
                     const evmc::address &contract) {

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
             const evmc::address &contract, const evmc::address &caller) 
{
  // auto tx1_start_time{std::chrono::steady_clock::now()};
  silkworm::EVM evm{block, state, silkworm::test::kShanghaiConfig};
  // set state_pool

  // evm.state_pool = &pool;
  // auto tx1_end_time{std::chrono::steady_clock::now()};
  // std::cout<<"internal 1:
  // "<<std::chrono::duration_cast<std::chrono::nanoseconds>(tx1_end_time-tx1_start_time).count()
  // <<" ns"<<std::endl;

  std::string input_str{
      "1ab06ee500000000000000000000000000000000000000000000000000000000000000"
      "0a000000000000000000000000000000000000000000000000000000000000"};
  std::random_device rd;
  for (size_t i = 0; i < 4; i++) { // 在input_str尾部添加随机数来添加随机性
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

  if (res.status == EVMC_SUCCESS) {
  } else {
    std::cout << "res.status: " << res.status << std::endl;
  }
}