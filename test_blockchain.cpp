// Freeminer
// SPDX-License-Identifier: LGPL-2.1-or-later

#include <iostream>
#include <string>
#include <vector>

#include "src/blockchain/blockchain.h"

using namespace std;

int main() {
    cout << "Testing blockchain system..." << endl;
    
    // 1. 创建区块链客户端
    Address player_address = "player_12345678";
    BlockchainClient client(player_address);
    
    // 2. 初始化客户端
    vector<Address> peers;
    if (!client.init(peers)) {
        cout << "Failed to initialize blockchain client" << endl;
        return -1;
    }
    
    // 3. 启动客户端
    client.start();
    
    // 4. 创建一笔交易
    TransactionOutput output;
    output.value = 100;
    output.address = "player_87654321";
    output.asset_id = "COIN";
    output.metadata = "Freeminer Coin";
    
    vector<TransactionOutput> outputs;
    outputs.push_back(output);
    
    Transaction tx = client.createTransaction(TransactionType::ASSET_TRANSFER, "Test transfer", outputs);
    
    cout << "Created transaction: " << tx.txid << endl;
    
    // 5. 发送交易
    if (client.sendTransaction(tx)) {
        cout << "Transaction sent successfully" << endl;
    } else {
        cout << "Failed to send transaction" << endl;
    }
    
    // 6. 挖矿
    Block new_block = client.mineBlock();
    if (new_block.header.height > 0) {
        cout << "Mined new block: " << new_block.calculateHash() << " at height " << new_block.header.height << endl;
    } else {
        cout << "Failed to mine block" << endl;
    }
    
    // 7. 获取区块高度
    uint32_t height = client.getBlockHeight();
    cout << "Current block height: " << height << endl;
    
    // 8. 停止客户端
    client.stop();
    
    cout << "Blockchain system test completed" << endl;
    return 0;
}
