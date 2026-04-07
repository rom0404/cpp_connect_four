#include <iostream>
#include <string>
#include <limits>
#include <algorithm>
#include <cstdlib>
#include <thread>
#include <chrono>
#include <vector>
#include <cstdint>
#include <unordered_map>

#define RESET   "\033[0m"
#define BOLD    "\033[1m"
#define RED     "\033[31m"
#define YELLOW  "\033[33m"
#define CYAN    "\033[36m"
#define WHITE   "\033[97m"
#define GREEN   "\033[32m"

struct GameSettings {
    int rows = 6;
    int cols = 7;
    int connect_n = 4;
    bool rotate = false;
    int starting_coins = 1;
    int coins_per_turn = 1;
};

class Board {
public:
    int rows, cols;
    int connectN;
    std::vector<std::vector<int>> grid;

    Board(int r = 6, int c = 7, int cn = 4) : rows(r), cols(c), connectN(cn) {
        reset();
    }

    void reset() {
        grid.assign(rows, std::vector<int>(cols, 0));
    }

    bool canDrop(int col) const {
        return col >= 0 && col < cols && grid[0][col] == 0;
    }

    int drop(int id, int col) {
        if (!canDrop(col)) return -1;
        for (int r = rows - 1; r >= 0; r--) {
            if (grid[r][col] == 0) {
                grid[r][col] = id;
                return r;
            }
        }
        return -1;
    }

    int dropNoHistory(int id, int col) {
        return drop(id, col);
    }

    bool checkLine(int id, int r, int c, int dr, int dc) const {
        for (int i = 0; i < connectN; i++) {
            int nr = r + i * dr;
            int nc = c + i * dc;
            if (nr < 0 || nr >= rows || nc < 0 || nc >= cols || grid[nr][nc] != id) {
                return false;
            }
        }
        return true;
    }

    bool playerIsWin(int id) const {
        for (int r = 0; r < rows; r++) {
            for (int c = 0; c < cols; c++) {
                if (grid[r][c] == id) {
                    if (c <= cols - connectN && checkLine(id, r, c, 0, 1)) return true;
                    if (r <= rows - connectN && checkLine(id, r, c, 1, 0)) return true;
                    if (r <= rows - connectN && c <= cols - connectN && checkLine(id, r, c, 1, 1)) return true;
                    if (r >= connectN - 1 && c <= cols - connectN && checkLine(id, r, c, -1, 1)) return true;
                }
            }
        }
        return false;
    }

    bool isDraw() const {
        for (int c = 0; c < cols; c++)
            if (canDrop(c)) return false;
        return true;
    }

    bool isFull() const {
        return isDraw();
    }

    Board clone() const {
        Board b(rows, cols, connectN);
        for (int r = 0; r < rows; r++)
            for (int c = 0; c < cols; c++)
                b.grid[r][c] = grid[r][c];
        return b;
    }

    void rotateAnticlockwiseGravity() {
        std::vector<std::vector<int>> old = grid;
        int oldRows = rows;
        int oldCols = cols;
        rows = oldCols;
        cols = oldRows;
        reset();
        for (int r = 0; r < oldRows; r++) {
            for (int c = 0; c < oldCols; c++) {
                if (old[r][c] != 0) {
                    int targetCol = r;
                    if (targetCol >= 0 && targetCol < cols)
                        dropNoHistory(old[r][c], targetCol);
                }
            }
        }
    }
};

struct TurnResolution {
    bool gameOver = false;
    int winner = 0; // 0 none, 1 player1, 2 player2/AI
    bool draw = false;
};

namespace AI {

    const int WIN_SCORE = 10000000;
    const int NONTERMINAL = 123456789;

    // --- Bitboard Data Structures ---
    struct Position {
        uint64_t current_player_mask = 0; // Bits of the player WHO IS TO MOVE
        uint64_t mask = 0;                // All pieces
        int moves = 0;

        bool canPlay(int col) const {
            return !(mask & top_mask(col));
        }

        void play(int col) {
            uint64_t move = (mask + bottom_mask(col)) & column_mask(col);
            current_player_mask ^= mask; 
            mask |= move;
            moves++;
        }

        // Returns true if the player with 'p_mask' has 4-in-a-row
        static bool isWin(uint64_t b) {
            if (b & (b >> 1) & (b >> 2) & (b >> 3)) return true;
            if (b & (b >> 7) & (b >> 14) & (b >> 21)) return true;
            if (b & (b >> 6) & (b >> 12) & (b >> 18)) return true;
            if (b & (b >> 8) & (b >> 16) & (b >> 24)) return true;
            return false;
        }

        static uint64_t top_mask(int col) { return (1ULL << 5) << (col * 7); }
        static uint64_t bottom_mask(int col) { return 1ULL << (col * 7); }
        static uint64_t column_mask(int col) { return 0x3FLL << (col * 7); }
        uint64_t key() const { return current_player_mask + mask; }
    };

    // --- Transposition Table ---
    struct TTEntry {
        uint64_t key;
        int8_t score;
        TTEntry() : key(0), score(0) {}
        TTEntry(uint64_t k, int8_t s) : key(k), score(s) {}
    };

    const size_t TT_SIZE = 1 << 20; // ~1 million entries
    TTEntry tt[TT_SIZE];

    void tt_store(uint64_t key, int score) {
        size_t idx = key % TT_SIZE;
        tt[idx] = TTEntry(key, (int8_t)score);
    }

    int tt_get(uint64_t key) {
        size_t idx = key % TT_SIZE;
        if (tt[idx].key == key) return tt[idx].score;
        return NONTERMINAL;
    }

    // --- Negamax with Alpha-Beta ---
    int negamax(Position pos, int alpha, int beta, int depth) {
        if (pos.moves == 42) return 0; // Draw

        // Check if the player whose turn it's NOT (who just moved) won.
        // In the recursive step, we always play then check if that player won.
        // Wait, the instant win loop below is more efficient.
        for (int c = 0; c < 7; c++) {
            if (pos.canPlay(c)) {
                Position next = pos;
                uint64_t move = (next.mask + Position::bottom_mask(c)) & Position::column_mask(c);
                if (Position::isWin(next.current_player_mask | move)) return (43 - next.moves) / 2;
            }
        }

        if (depth == 0) return 0;

        int max_score = (41 - pos.moves) / 2;
        int cached = tt_get(pos.key());
        if (cached != NONTERMINAL) return cached;

        if (beta > max_score) {
            beta = max_score;
            if (alpha >= beta) return beta;
        }

        int colOrder[] = {3, 2, 4, 1, 5, 0, 6};
        for (int c : colOrder) {
            if (pos.canPlay(c)) {
                Position next = pos;
                next.play(c);
                int score = -negamax(next, -beta, -alpha, depth - 1);
                if (score >= beta) return score;
                if (score > alpha) alpha = score;
            }
        }

        tt_store(pos.key(), alpha);
        return alpha;
    }

    // --- Fallback Vector-based logic ---
    int scoreWindow(const Board& b, int r, int c, int dr, int dc, int piece) {
        int countPiece = 0, countOppPiece = 0, countEmpty = 0;
        int opp = (piece == 1) ? 2 : 1;
        int connectN = b.connectN;
        for (int i = 0; i < connectN; i++) {
            int cell = b.grid[r + i * dr][c + i * dc];
            if (cell == piece) countPiece++;
            else if (cell == opp) countOppPiece++;
            else countEmpty++;
        }
        int score = 0;
        if (countPiece == connectN) score += 10000;
        else if (countPiece == connectN - 1 && countEmpty == 1) score += 50;
        else if (countPiece == connectN - 2 && countEmpty == 2) score += 10;
        if (countOppPiece == connectN - 1 && countEmpty == 1) score -= 80;
        else if (countOppPiece == connectN - 2 && countEmpty == 2) score -= 15;
        return score;
    }

    int evaluateBoard(const Board& b) {
        int connectN = b.connectN;
        int centerScore = 0;
        int centerCol = b.cols / 2;
        for (int r = 0; r < b.rows; r++) if (b.grid[r][centerCol] == 2) centerScore += 30;
        int sTotal = 0;
        for (int r = 0; r < b.rows; r++)
            for (int c = 0; c <= b.cols - connectN; c++) {
                sTotal += scoreWindow(b, r, c, 0, 1, 2); sTotal -= scoreWindow(b, r, c, 0, 1, 1);
            }
        for (int c = 0; c < b.cols; c++)
            for (int r = 0; r <= b.rows - connectN; r++) {
                sTotal += scoreWindow(b, r, c, 1, 0, 2); sTotal -= scoreWindow(b, r, c, 1, 0, 1);
            }
        for (int r = 0; r <= b.rows - connectN; r++)
            for (int c = 0; c <= b.cols - connectN; c++) {
                sTotal += scoreWindow(b, r, c, 1, 1, 2); sTotal -= scoreWindow(b, r, c, 1, 1, 1);
            }
        for (int r = connectN - 1; r < b.rows; r++)
            for (int c = 0; c <= b.cols - connectN; c++) {
                sTotal += scoreWindow(b, r, c, -1, 1, 2); sTotal -= scoreWindow(b, r, c, -1, 1, 1);
            }
        return centerScore + sTotal;
    }

    int minimax(Board board, int depth, bool maximizing, int alpha, int beta, bool rotateEnabled, int turnTokensRemaining, int tokensPerTurn) {
        bool isTurnEnd = (turnTokensRemaining <= 1);
        bool p1Win = board.playerIsWin(1), p2Win = board.playerIsWin(2);
        if (p2Win && !p1Win) return WIN_SCORE + depth;
        if (p1Win && !p2Win) return -WIN_SCORE - depth;
        if (rotateEnabled && isTurnEnd) {
            Board temp = board.clone(); temp.rotateAnticlockwiseGravity();
            bool p1RotWin = temp.playerIsWin(1), p2RotWin = temp.playerIsWin(2);
            if (p2RotWin && !p1RotWin) return WIN_SCORE + depth;
            if (p1RotWin && !p2RotWin) return -WIN_SCORE - depth;
        }
        if (depth == 0 || board.isFull()) return evaluateBoard(board);
        if (isTurnEnd && rotateEnabled) board.rotateAnticlockwiseGravity();
        if (maximizing) {
            int maxEval = std::numeric_limits<int>::min();
            for (int c = 0; c < board.cols; c++) {
                if (!board.canDrop(c)) continue;
                Board copy = board.clone(); copy.drop(2, c);
                int eval = minimax(copy, isTurnEnd ? depth - 1 : depth, isTurnEnd ? false : true, alpha, beta, rotateEnabled, isTurnEnd ? tokensPerTurn : turnTokensRemaining - 1, tokensPerTurn);
                maxEval = std::max(maxEval, eval); alpha = std::max(alpha, eval);
                if (beta <= alpha) break;
            }
            return maxEval;
        } else {
            int minEval = std::numeric_limits<int>::max();
            for (int c = 0; c < board.cols; c++) {
                if (!board.canDrop(c)) continue;
                Board copy = board.clone(); copy.drop(1, c);
                int eval = minimax(copy, isTurnEnd ? depth - 1 : depth, isTurnEnd ? true : false, alpha, beta, rotateEnabled, isTurnEnd ? tokensPerTurn : turnTokensRemaining - 1, tokensPerTurn);
                minEval = std::min(minEval, eval); beta = std::min(beta, eval);
                if (beta <= alpha) break;
            }
            return minEval;
        }
    }

    std::pair<int, int> makeMove(Board& board, int difficulty, const GameSettings& settings, int tokensRemaining) {
        // Optimized 7x6 standard game path
        if (settings.rows == 6 && settings.cols == 7 && settings.connect_n == 4 && !settings.rotate && settings.coins_per_turn == 1 && settings.starting_coins == 1) {
            Position pos;
            // board.grid[r][c] == 1 is Human, 2 is AI.
            // When makeMove is called, it is AI's turn (Player 2).
            // pos.current_player_mask should be AI bits.
            uint64_t p1_mask = 0, p2_mask = 0;

            for (int c = 0; c < 7; c++) {
                int h = 0;
                for (int r = 5; r >= 0; r--) {
                    if (board.grid[r][c] != 0) {
                        uint64_t bit = 1ULL << (c * 7 + h);
                        if (board.grid[r][c] == 1) p1_mask |= bit;
                        else p2_mask |= bit;
                        h++;
                        pos.moves++;
                    }
                }
            }
            pos.mask = p1_mask | p2_mask;
            pos.current_player_mask = p2_mask; // It's AI's turn

            int bestCol = -1, bestScore = -1000;
            int colOrder[] = {3, 2, 4, 1, 5, 0, 6};
            for (int c : colOrder) {
                if (pos.canPlay(c)) {
                    Position next = pos;
                    uint64_t move = (next.mask + Position::bottom_mask(c)) & Position::column_mask(c);
                    // Check if AI wins with this move
                    if (Position::isWin(next.current_player_mask | move)) return {c, (43 - next.moves) / 2};
                    
                    next.play(c);
                    int score = -negamax(next, -22, 22, difficulty);
                    if (score > bestScore) {
                        bestScore = score;
                        bestCol = c;
                    }
                }
            }
            return {bestCol, bestScore > 0 ? (42 - pos.moves - bestScore * 2) : -1};
        }

        // --- Fallback logic ---
        std::vector<int> colOrder;
        for (int i = 0; i < board.cols; i++) colOrder.push_back(i);
        std::sort(colOrder.begin(), colOrder.end(), [&](int a, int b) { return std::abs(a - board.cols / 2) < std::abs(b - board.cols / 2); });
        int bestScore = std::numeric_limits<int>::min(), bestCol = board.cols / 2;
        for (int c : colOrder) {
            if (!board.canDrop(c)) continue;
            Board copy = board.clone(); copy.drop(2, c);
            int eval = minimax(copy, tokensRemaining > 1 ? difficulty : difficulty - 1, tokensRemaining > 1, bestScore, std::numeric_limits<int>::max(), settings.rotate, tokensRemaining > 1 ? tokensRemaining - 1 : settings.coins_per_turn, settings.coins_per_turn);
            if (eval > bestScore) { bestScore = eval; bestCol = c; }
        }
        return {bestCol, bestScore > WIN_SCORE / 2 ? (difficulty - (bestScore - WIN_SCORE)) : -1};
    }
}

void clearScreen() {
#ifdef _WIN32
    system("cls");
#else
    std::cout << "\033[2J\033[H";
#endif
}

void printBoard(const Board& b) {
    #define BG_YELLOW "\033[43m"
    #define BG_RED    "\033[41m"
    std::string sep = "  +";
    for (int c = 0; c < b.cols; c++) sep += "---+";
    std::cout << "\n" << sep << "\n";
    for (int r = 0; r < b.rows; r++) {
        std::cout << "  |";
        for (int c = 0; c < b.cols; c++) {
            int cell = b.grid[r][c];
            if (cell == 1) std::cout << BOLD << BG_YELLOW << "   " << RESET << "|";
            else if (cell == 2) std::cout << BOLD << BG_RED << "   " << RESET << "|";
            else std::cout << "   |";
        }
        std::cout << "\n" << sep << "\n";
    }
    std::cout << CYAN << "   ";
    for (int c = 0; c < b.cols; c++) {
        int idx = c + 1;
        if (idx < 10) std::cout << " " << idx << "  "; else std::cout << " " << idx << " ";
    }
    std::cout << RESET << "\n\n";
}

void printTitle() {
    std::cout << BOLD << CYAN << R"(
   ____                            _     _  _
  / ___|___  _ __  _ __   ___  ___| |_  | || |
 | |   / _ \| '_ \| '_ \ / _ \/ __| __| | || |_
 | |__| (_) | | | | | | |  __/ (__| |_  |__   _|
  \____\___/|_| |_|_| |_|\___|\___|\__|    |_|
)" << RESET << "\n";
}

void pauseMs(int ms) { std::this_thread::sleep_for(std::chrono::milliseconds(ms)); }

int getNumberInput(const std::string& prompt, int def, int minVal, int maxVal) {
    std::cout << GREEN << prompt << " [" << def << "]: " << RESET;
    std::string line; std::getline(std::cin, line);
    if (line.empty()) return def;
    try { int val = std::stoi(line); return std::max(minVal, std::min(maxVal, val)); } catch (...) { return def; }
}

GameSettings getGameSettingsFromUser() {
    GameSettings s;
    while (true) {
        clearScreen();
        printTitle();
        std::cout << BOLD << WHITE << "--- Game Configuration ---\n" << RESET;
        std::cout << "  1  Board Width (Columns): " << CYAN << s.cols << RESET << "\n";
        std::cout << "  2  Board Height (Rows):   " << CYAN << s.rows << RESET << "\n";
        std::cout << "  3  N to win:              " << CYAN << s.connect_n << RESET << "\n";
        std::cout << "  4  Starting Coins:        " << CYAN << s.starting_coins << RESET << "\n";
        std::cout << "  5  Coins per Turn:        " << CYAN << s.coins_per_turn << RESET << "\n";
        std::cout << "  6  Gravity Rotation:      " << CYAN << (s.rotate ? "Enabled" : "Disabled") << RESET << "\n";
        std::cout << "  s  START GAME\n";
        std::cout << "  q  Back to Main Menu\n\n";
        std::cout << "  Choose to modify or 's' to start: ";
        
        std::string choice; std::getline(std::cin, choice);
        if (choice == "s" || choice == "S") return s;
        if (choice == "q" || choice == "Q") return s; // Handled in main
        
        if (choice == "1") s.cols = getNumberInput("Enter Board Width", s.cols, 1, 50);
        else if (choice == "2") s.rows = getNumberInput("Enter Board Height", s.rows, 1, 50);
        else if (choice == "3") s.connect_n = getNumberInput("Enter N to win", s.connect_n, 1, std::max(s.rows, s.cols));
        else if (choice == "4") s.starting_coins = getNumberInput("Starting Coins", s.starting_coins, 1, 100);
        else if (choice == "5") s.coins_per_turn = getNumberInput("Coins per Turn", s.coins_per_turn, 1, 100);
        else if (choice == "6") {
            std::cout << GREEN << "Enable rotation? (y/n): " << RESET;
            std::string line; std::getline(std::cin, line);
            s.rotate = (line == "y" || line == "Y");
        }
    }
}

int getDifficultyFromUser() { return getNumberInput("Select AI difficulty (search depth)", 5, 1, 100); }

int getPlayerInput(const std::string& playerName, int playerId, int cols) {
    const char* color = (playerId == 1) ? YELLOW : RED;
    while (true) {
        std::cout << BOLD << color << playerName << RESET << " - enter column " << CYAN << "(1-" << cols << ")" << RESET << ", " << GREEN << "q" << RESET << "=quit: ";
        std::string line; std::getline(std::cin, line);
        if (line == "q" || line == "Q") return -3;
        try { int col = std::stoi(line) - 1; if (col >= 0 && col < cols) return col; } catch (...) {}
        std::cout << RED << "  Invalid input. Try again.\n" << RESET;
    }
}

TurnResolution processTurn(Board& board, bool rotateEnabled) {
    TurnResolution res;
    if (board.playerIsWin(1) || board.playerIsWin(2)) {
        res.gameOver = true;
        if (board.playerIsWin(1) && !board.playerIsWin(2)) res.winner = 1;
        else if (board.playerIsWin(2) && !board.playerIsWin(1)) res.winner = 2;
        else res.draw = true;
        return res;
    }
    if (rotateEnabled) {
        clearScreen(); std::cout << CYAN << "Board before rotation:\n" << RESET; printBoard(board); pauseMs(900);
        board.rotateAnticlockwiseGravity();
        clearScreen(); std::cout << CYAN << "Board after rotation:\n" << RESET; printBoard(board); pauseMs(900);
        if (board.playerIsWin(1) || board.playerIsWin(2)) {
            res.gameOver = true;
            if (board.playerIsWin(1) && !board.playerIsWin(2)) res.winner = 1;
            else if (board.playerIsWin(2) && !board.playerIsWin(1)) res.winner = 2;
            else res.draw = true;
            return res;
        }
    }
    if (board.isDraw()) { res.gameOver = true; res.draw = true; }
    return res;
}

void playSinglePlayer(int difficulty, const GameSettings& settings) {
    Board board(settings.rows, settings.cols, settings.connect_n);
    int currentId = 1; std::string humanName = "You (Yellow)", aiName = "AI (Red)", aiForecast = "";
    bool isFirstTurnOfGame = true;
    while (true) {
        int dropAmount = isFirstTurnOfGame ? settings.starting_coins : settings.coins_per_turn;
        for (int i = 0; i < dropAmount; i++) {
            clearScreen(); printBoard(board);
            if (currentId == 1 && !aiForecast.empty()) std::cout << aiForecast << "\n";
            std::cout << BOLD << WHITE << "Drops remaining this turn: " << (dropAmount - i) << "\n" << RESET;
            if (currentId == 1) {
                int input = getPlayerInput(humanName, 1, board.cols);
                if (input == -3) { std::cout << "\nGoodbye!\n"; return; }
                if (board.drop(currentId, input) == -1) { std::cout << RED << "  Column full!\n" << RESET; pauseMs(700); i--; continue; }
            } else {
                std::cout << BOLD << RED << aiName << RESET << " is thinking...\n";
                auto moveRes = AI::makeMove(board, difficulty, settings, dropAmount - i);
                board.drop(currentId, moveRes.first);
                std::cout << BOLD << RED << aiName << RESET << " played column " << CYAN << (moveRes.first + 1) << RESET << "\n";
                if (moveRes.second != -1) aiForecast = std::string(BOLD) + "\033[35mAI calculation reveals a forced win in " + std::to_string(moveRes.second) + " moves!" + RESET;
                else aiForecast = "";
                pauseMs(700);
            }
            if (board.playerIsWin(currentId)) break;
            if (board.isFull()) break;
        }
        TurnResolution res = processTurn(board, settings.rotate);
        if (res.gameOver) {
            clearScreen(); printBoard(board);
            if (res.draw) std::cout << BOLD << WHITE << "\n  --- It's a draw! ---\n\n" << RESET;
            else if (res.winner == 1) std::cout << BOLD << YELLOW << "\n  *** You win! ***\n\n" << RESET;
            else std::cout << BOLD << RED << "\n  *** AI wins! ***\n\n" << RESET;
            return;
        }
        currentId = (currentId == 1) ? 2 : 1;
        isFirstTurnOfGame = false;
    }
}

void playMultiplayer(const GameSettings& settings) {
    Board board(settings.rows, settings.cols, settings.connect_n);
    int currentId = 1; std::string p1 = "Player 1 (Yellow)", p2 = "Player 2 (Red)";
    std::cout << GREEN << "Enter Player 1 name: " << RESET; std::string name1; std::getline(std::cin, name1); if (!name1.empty()) p1 = name1 + " (Yellow)";
    std::cout << GREEN << "Enter Player 2 name: " << RESET; std::string name2; std::getline(std::cin, name2); if (!name2.empty()) p2 = name2 + " (Red)";
    bool isFirstTurnOfGame = true;
    while (true) {
        std::string name = (currentId == 1) ? p1 : p2;
        int dropAmount = isFirstTurnOfGame ? settings.starting_coins : settings.coins_per_turn;
        for (int i = 0; i < dropAmount; i++) {
            clearScreen(); printBoard(board);
            std::cout << BOLD << WHITE << "Drops remaining this turn: " << (dropAmount - i) << "\n" << RESET;
            int input = getPlayerInput(name, currentId, board.cols);
            if (input == -3) { std::cout << "\nGoodbye!\n"; return; }
            if (board.drop(currentId, input) == -1) { std::cout << RED << "  Column full!\n" << RESET; pauseMs(700); i--; continue; }
            if (board.playerIsWin(currentId)) break;
            if (board.isFull()) break;
        }
        TurnResolution res = processTurn(board, settings.rotate);
        if (res.gameOver) {
            clearScreen(); printBoard(board);
            if (res.draw) std::cout << BOLD << WHITE << "\n  --- It's a draw! ---\n\n" << RESET;
            else if (res.winner == 1) std::cout << BOLD << YELLOW << "\n  *** " << p1 << " wins! ***\n\n" << RESET;
            else std::cout << BOLD << RED << "\n  *** " << p2 << " wins! ***\n\n" << RESET;
            return;
        }
        currentId = (currentId == 1) ? 2 : 1;
        isFirstTurnOfGame = false;
    }
}

int main() {
    while (true) {
        clearScreen(); printTitle();
        std::cout << BOLD << WHITE << "  Main Menu\n" << RESET;
        std::cout << "  1  Single Player (vs AI)\n  2  Multiplayer (local)\n  q  Quit\n\n  Choose: ";
        std::string choice; std::getline(std::cin, choice);
        if (choice == "1") { GameSettings s = getGameSettingsFromUser(); playSinglePlayer(getNumberInput("Select AI search depth", 8, 1, 100), s); std::cout << CYAN << "Press Enter to return to menu..."; std::string dummy; std::getline(std::cin, dummy); }
        else if (choice == "2") { GameSettings s = getGameSettingsFromUser(); playMultiplayer(s); std::cout << CYAN << "Press Enter to return to menu..."; std::string dummy; std::getline(std::cin, dummy); }
        else if (choice == "q" || choice == "Q") break;
    }
    return 0;
}