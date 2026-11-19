#include <iostream>
#include <vector>
#include <algorithm>
#include <random>
#include <chrono>
#include <string>
#include <stdexcept>
#include <fstream>
#include "../lib/pcg-cpp-0.98/include/pcg_random.hpp"

pcg32 rng(pcg_extras::seed_seq_from<std::random_device>{});

enum PieceType { General, Advisor, Elephant, Chariot, Horse, Cannon, Soldier };
int adj[32][4];


const char RED_PIECES[]   = {'k', 'a', 'e', 'r', 'n', 'c', 'p'};
const char BLACK_PIECES[] = {'K', 'A', 'E', 'R', 'N', 'C', 'P'};

bool can_eat(int idx, const std::vector<int>& board) {
    int p = board[idx];
    if (p == -1) return false;
    int c = (p < 8)? 0: 1;
    int t = p % 8;
    if(t == Cannon){
        for(int i = 0; i < 4; i++){
            bool platform = false;
            int ptr = idx;
            while(!platform){
                ptr = adj[ptr][i];
                if(ptr == 32)
                    break;
                if(board[ptr] != -1)
                    platform = true;
            }
            if(!platform) continue;
            while(true){
                ptr = adj[ptr][i];
                if(ptr == 32) break;
                if(board[ptr] != -1){
                    int c_jmp = (board[ptr] < 8)? 0: 1;
                    if(c_jmp != c) return true;
                    break;
                }
            }
        }
        return false;
    }

    for(int i = 0; i < 4; i++){

        int next_sq = adj[idx][i];
        if (next_sq == 32) continue;
        
        int p_adj = board[next_sq];
        if (p_adj == -1) continue;
        int c_adj = (p_adj < 8)? 0: 1;
        if(c == c_adj) continue;
        int t_adj = p_adj % 8;
        if (t == Soldier && t_adj == General) return true;
        if (t == General && t_adj == Soldier) continue;
        if(t <= t_adj) return true;        
    }

    return false;
}

bool piece_can_eat_type(int t_att, int t_tar) {
    if (t_att == Cannon) return true; 
    if (t_att == Soldier && t_tar == General) return true; 
    if (t_att == General && t_tar == Soldier) return false; 
    return t_att <= t_tar;
}

bool has_enough_threats(const std::vector<PieceType>& side_pieces) {
    int counts[7] = {0};
    for (PieceType pt : side_pieces) {
        counts[pt]++;
    }

    for (PieceType pt : side_pieces) {
        int threat_count = 0;
        for (int opp_type = 0; opp_type < 7; opp_type++) {
            if (piece_can_eat_type(opp_type, pt)) {
                threat_count += counts[opp_type];
            }
        }
        // 如果有任何棋子，對方能吃它的棋子總數 < 2，則此組合無效
        if (threat_count < 2) {
            return false;
        }
    }
    return true;
}


bool is_valid_board(const std::vector<int>& board) {
    for(int i = 0; i < 32; i++){
        if(can_eat(i, board))
            return false;
    }
    
    return true;
}

std::string board_to_fen(const std::vector<int>& board) {
    std::string fen = "";
    
    for (int r = 0; r < 4; ++r) {
        int empty_count = 0;
        for (int c = 0; c < 8; ++c) {
            int idx = r * 8 + c;
            
            if (board[idx] == -1) {
                empty_count++;
            } else {
                if (empty_count > 0) {
                    fen += std::to_string(empty_count);
                    empty_count = 0;
                }
                
                int type = board[idx] % 8;
                if (board[idx] < 8) {
                    fen += RED_PIECES[type]; 
                } else {
                    fen += BLACK_PIECES[type];
                }
            }
        }
        if (empty_count > 0) {
            fen += std::to_string(empty_count);
        }
        if (r < 3) {
            fen += "/";
        }
    }
    
    fen += " r";
    return fen;
}

void generate_balanced_banqi_board(std::vector<PieceType> source_pool) {
    
    // decide 7-9 pieces
    int n = 7 + (rng() % 3);
        
    // decide piecetype
    std::vector<PieceType> side_pieces;
    while(true){
        side_pieces.clear();
        std::shuffle(source_pool.begin(), source_pool.end(), rng);
        for(int i = 0; i < n; ++i) {
            side_pieces.push_back(source_pool[i]);
        }
        if(has_enough_threats(side_pieces))
            break;
    }
    
    
    // define up and down position
    std::vector<int> left_positions = {
        0, 1, 2, 3, 4, 5, 6, 7,
        8, 9, 10, 11, 12, 13, 14, 15
    };
    std::vector<int> right_positions = {
        16, 17, 18, 19, 20, 21, 22, 23,
        24, 25, 26, 27, 28, 29, 30, 31
    };
    std::vector<int> board(32, -1);
    
    // two part way
    while (true) {
        std::fill(board.begin(), board.end(), -1);
        
        std::shuffle(left_positions.begin(), left_positions.end(), rng);
        std::shuffle(right_positions.begin(), right_positions.end(), rng);
        int left_color = rng() % 2; 

        for(int i = 0; i < n; ++i) {
            int l_idx = left_positions[i];
            int r_idx = right_positions[i];

            PieceType pt = side_pieces[i];
            if (left_color == 0) {
                board[l_idx] = pt;
                board[r_idx] = pt + 8;
            } else {
                board[l_idx] = pt + 8;
                board[r_idx] = pt;    
            }
        }

        if (is_valid_board(board)) {
            break;
        }
    }

    std::string fen_result = board_to_fen(board);
    
    std::ofstream outfile("board.txt", std::ios::app);
    if (outfile.is_open()) {
        outfile << fen_result << std::endl;
        outfile.close();
        std::cout << "Success!" << std::endl;
    } else {
        std::cerr << "Error!" << std::endl;
    }
}
const int DIR[4] = {-8, 8, -1, 1};
void init_array(int adj[32][4]){
    for(int i = 0; i < 32; i++){
        for(int j = 0; j < 4; j++)
            adj[i][j] = 32;
    }
    for(int i = 0; i < 32; i++){
        for(int j = 0; j < 4; j++){
            int next = i + DIR[j];
            if(next < 32 && next >= 0 && ((next % 8 == i % 8) || (next / 8 == i / 8)))
            adj[i][j] = next;
        }
    }
}

int main(int argc, char* argv[]) {
    if (argc != 2) {
        std::cerr << "Usage: " << argv[0] << " [number of position (n > 0)]" << std::endl;
        return 1;
    }

    std::string count_input;
    count_input = argv[1];
    

    int board_count;
    try {
        if (count_input.empty() || count_input.find_first_not_of("0123456789") != std::string::npos) {
            throw std::invalid_argument("invalid board count");
        }
        board_count = std::stoi(count_input);
        if (board_count <= 0) {
            throw std::invalid_argument("non-positive board count");
        }
    } catch (const std::exception&) {
        std::cerr << "Error!" << std::endl;
        return 1;
    }

    init_array(adj);
    // lv3
    std::vector<PieceType> source_pool = {General, Advisor, Advisor, Elephant, Elephant, 
                                          Chariot, Chariot, Horse, Horse, Cannon, Cannon,
                                          Soldier, Soldier, Soldier, Soldier, Soldier};
    // lv2: 無循環（只有兵）
    std::vector<PieceType> no_g = source_pool;
    no_g.erase(std::remove(no_g.begin(), no_g.end(), General), no_g.end());
    // lv2: 無循環（只有將）
    std::vector<PieceType> no_s = source_pool;
    no_s.erase(std::remove(no_s.begin(), no_s.end(), Soldier), no_s.end());
    
    // lv1: 無炮無循環（只有兵）
    std::vector<PieceType> no_c_no_g = no_g;
    no_c_no_g.erase(std::remove(no_c_no_g.begin(), no_c_no_g.end(), Cannon), no_c_no_g.end());
    // lv1: 無炮
    std::vector<PieceType> no_c = source_pool;
    no_c.erase(std::remove(no_c.begin(), no_c.end(), Cannon), no_c.end());
    

    // 依序為 lv1 兩種、lv2 兩種，以及 lv3 無限制。
    const std::vector<std::vector<PieceType>> pools = {
        no_c_no_g, no_c, no_g, no_s, source_pool
    };
    const int type_count = static_cast<int>(pools.size());

    if (board_count % 6 == 0) {
        const int base_count = board_count / 6;
        for (int type = 0; type < type_count; ++type) {
            const int count = base_count * (type == type_count - 1 ? 2 : 1);
            for (int i = 0; i < count; ++i) {
                generate_balanced_banqi_board(pools[type]);
            }
        }
    } else {
        const int start = std::uniform_int_distribution<int>(0, type_count - 1)(rng);
        for (int i = 0; i < board_count; ++i) {
            const int type = (start + i % type_count) % type_count;
            generate_balanced_banqi_board(pools[type]);
        }
    }
    return 0;
}
