# R-Evmone
Blockchain is a decentralized distributed ledger that ensures data immutability. It has implemented the concept of smart contracts, which are self-executing programs defined and invoked by users in the form of transactions and deterministically executed across all replicas. In recent years, with the development of high-performance consensus protocols, the relatively inefficient execution of smart contracts has gradually replaced consensus performance as a bottleneck for blockchain system performance. As the current standard, Ethereum-like contracts based on stack-based virtual machines, although simple in structure and easy to implement, have slow execution efficiency and are difficult to optimize for complex contracts.



To address these issues, this project proposes and implements an intelligent contract execution technology based on a register-based virtual machine. By pre-executing stack-based contract bytecode off-chain and transforming it into a streamlined register-based instruction set, the execution is performed on-chain through a register-based virtual machine, which improves execution efficiency. In addition, this paper also designs a code block reuse optimization method based on the state generated during transaction runtime to streamline on-chain execution overhead, further improving the efficiency of on-chain smart contract execution. Experimental results based on benchmark tests verify the effectiveness of the proposed technology.



To run this project, make build in the root directory and test the code with `test.cpp`， this file deploys two types of contracts and emits several transactions to investigate the larger throughput and shorter latency R-Evmone can provide.
