#include <fstream>
#include <vector>
#include <algorithm>
#include <unordered_map>

#include "config.h"

extern int brCount; // 分支计数
std::vector<int> tree_edge[MAXN]; // 邻接表
int parent[MAXN]; // 记录每个节点的父节点,根节点的父节点为自身
std::vector<int> leaves; // 记录叶节点
bool isLeaf[MAXN]; // 标记是否为叶节点
std::vector<int> leaf_path[MAXN]; // 记录每个叶节点的约束路径
std::unordered_map<int, int> leaf_pathNode_index_map[MAXN]; // 对每个叶节点，保存其约束路径中的元素到路径序号的映射

std::unordered_map<int, std::vector<int>> node_to_leaves; // 记录每个节点对应的叶节点列表

void add_edge(int u, int v) {
    tree_edge[u].push_back(v);
    parent[v] = u; 
} // 单向边 父节点 

void load_edges() {
    std::ifstream edgeInfo("output/edges.txt"); // 读取边信息
    int u, v;
    while (edgeInfo >> u >> v) {
        add_edge(u, v); 
    }
}

void load_leaf_path() {
    for (int &leaf : leaves) {
        leaf_path[leaf].clear();
        leaf_pathNode_index_map[leaf].clear();

        int now = leaf;
        while (parent[now] != now) {
            leaf_path[leaf].push_back(now);
            now = parent[now];
        }
        leaf_path[leaf].push_back(now);
        // 反转以得到从根节点到当前节点的约束路径
        std::reverse(leaf_path[leaf].begin(), leaf_path[leaf].end()); 
        // 建立 leaf_pathNode_index_map
        for(int j = 0; j < leaf_path[leaf].size(); ++j) {
            leaf_pathNode_index_map[leaf][leaf_path[leaf][j]] = j;
        }
    }  
}

void load_node_to_leaves() {
    node_to_leaves.clear();
    for (int &leaf : leaves) {
        for (int &node : leaf_path[leaf]) {
            node_to_leaves[node].push_back(leaf);
        }
    }
}

void load_tree_info(){
    for (int i = 0; i < brCount * 2; ++i) {
        tree_edge[i].clear();
        parent[i] = i; // 初始化父节点为自身
    }
    load_edges(); // 加载边信息

    leaves.clear(); // 清空叶节点列表
    for (int i = 0; i < brCount * 2; ++i) {
        isLeaf[i] = false;
        if (tree_edge[i].empty()) {
            leaves.push_back(i); // 没有子节点的节点是叶节点
            isLeaf[i] = true;
        }
    }

    load_leaf_path(); // 加载叶节点路径信息
    load_node_to_leaves(); // 加载节点到其所统治叶节点列表的映射
}



