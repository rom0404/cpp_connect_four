#include <iostream>
#include <string>
#include <limits>
#include <algorithm>
#include <cstdlib>
#include <thread>
#include <chrono>
#include <vector>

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

    const int NONTERMINAL = 123456789;

    int evaluateWindow(const std::vector<int>& window, int piece, int connectN) {
        int score = 0;
        int opp = (piece == 1) ? 2 : 1;
        int countPiece = 0, countOpp = 0, countEmpty = 0;

        for (int x : window) {
            if (x == piece) countPiece++;
            else if (x == opp) countOpp++;
            else countEmpty++;
        }

        if (countPiece == connectN) score += 10000;
        else if (countPiece == connectN - 1 && countEmpty == 1) score += 50;
        else if (countPiece == connectN - 2 && countEmpty == 2) score += 10;

        if (countOpp == connectN - 1 && countEmpty == 1) score -= 80;
        else if (countOpp == connectN - 2 && countEmpty == 2) score -= 15;

        return score;
    }

    int evaluateBoard(const Board& b) {
        int score = 0;
        int connectN = b.connectN;

        int centerCol = b.cols / 2;
        int centerCount = 0;
        for (int r = 0; r < b.rows; r++)
            if (b.grid[r][centerCol] == 2) centerCount++;
        score += centerCount * 30;

        auto evalDir = [&](int r, int c, int dr, int dc) {
            std::vector<int> w(connectN);
            for (int i = 0; i < connectN; i++) w[i] = b.grid[r + i * dr][c + i * dc];
            score += evaluateWindow(w, 2, connectN);
            score -= evaluateWindow(w, 1, connectN);
        };

        for (int r = 0; r < b.rows; r++)
            for (int c = 0; c <= b.cols - connectN; c++) evalDir(r, c, 0, 1);

        for (int c = 0; c < b.cols; c++)
            for (int r = 0; r <= b.rows - connectN; r++) evalDir(r, c, 1, 0);

        for (int r = 0; r <= b.rows - connectN; r++)
            for (int c = 0; c <= b.cols - connectN; c++) evalDir(r, c, 1, 1);

        for (int r = connectN - 1; r < b.rows; r++)
            for (int c = 0; c <= b.cols - connectN; c++) evalDir(r, c, -1, 1);

        return score;
    }

    int scorePositionAfterTurn(const Board& board, int depth, bool rotateEnabled) {
        bool aiBefore = board.playerIsWin(2);
        bool humanBefore = board.playerIsWin(1);

        if (aiBefore && !humanBefore) return 10000000 + depth;
        if (humanBefore && !aiBefore) return -10000000 - depth;
        if (aiBefore && humanBefore) return 0;

        if (rotateEnabled) {
            Board temp = board.clone();
            temp.rotateAnticlockwiseGravity();

            bool aiAfter = temp.playerIsWin(2);
            bool humanAfter = temp.playerIsWin(1);

            if (aiAfter && !humanAfter) return 10000000 + depth;
            if (humanAfter && !aiAfter) return -10000000 - depth;
            if (aiAfter && humanAfter) return 0;
        }

        if (depth == 0 || board.isFull())
            return evaluateBoard(board);

        return NONTERMINAL;
    }

    int minimax(Board board, int depth, bool maximizing, int alpha, int beta, bool rotateEnabled, int turnTokensRemaining, int tokensPerTurn) {
        bool isTurnEnd = (turnTokensRemaining <= 1);
        int scored = scorePositionAfterTurn(board, depth, rotateEnabled);

        if (scored != NONTERMINAL && isTurnEnd) return scored;
        if (depth == 0 && isTurnEnd) return evaluateBoard(board);

        if (isTurnEnd && rotateEnabled) {
            board.rotateAnticlockwiseGravity();
        }

        if (maximizing) {
            int maxEval = std::numeric_limits<int>::min();
            for (int c = 0; c < board.cols; c++) {
                if (!board.canDrop(c)) continue;
                Board copy = board.clone();
                copy.drop(2, c);
                
                int eval;
                if (!isTurnEnd) {
                    eval = minimax(copy, depth, true, alpha, beta, rotateEnabled, turnTokensRemaining - 1, tokensPerTurn);
                } else {
                    eval = minimax(copy, depth - 1, false, alpha, beta, rotateEnabled, tokensPerTurn, tokensPerTurn);
                }
                
                maxEval = std::max(maxEval, eval);
                alpha = std::max(alpha, eval);
                if (beta <= alpha) break;
            }
            return maxEval;
        } else {
            int minEval = std::numeric_limits<int>::max();
            for (int c = 0; c < board.cols; c++) {
                if (!board.canDrop(c)) continue;
                Board copy = board.clone();
                copy.drop(1, c);
                
                int eval;
                if (!isTurnEnd) {
                    eval = minimax(copy, depth, false, alpha, beta, rotateEnabled, turnTokensRemaining - 1, tokensPerTurn);
                } else {
                    eval = minimax(copy, depth - 1, true, alpha, beta, rotateEnabled, tokensPerTurn, tokensPerTurn);
                }
                
                minEval = std::min(minEval, eval);
                beta = std::min(beta, eval);
                if (beta <= alpha) break;
            }
            return minEval;
        }
    }

    std::pair<int, int> makeMove(Board& board, int difficulty, const GameSettings& settings, int tokensRemaining) {
        int actual_depth = difficulty;
        if (actual_depth < 1) actual_depth = 1;

        int bestScore = std::numeric_limits<int>::min();
        int bestCol = board.cols / 2;

        for (int c = 0; c < board.cols; c++) {
            if (!board.canDrop(c)) continue;
            Board copy = board.clone();
            copy.drop(2, c);
            
            int eval;
            if (tokensRemaining > 1) {
                eval = minimax(copy, actual_depth, true, std::numeric_limits<int>::min(), std::numeric_limits<int>::max(), settings.rotate, tokensRemaining - 1, settings.coins_per_turn);
            } else {
                eval = minimax(copy, actual_depth - 1, false, std::numeric_limits<int>::min(), std::numeric_limits<int>::max(), settings.rotate, settings.coins_per_turn, settings.coins_per_turn);
            }

            if (eval > bestScore) {
                bestScore = eval;
                bestCol = c;
            }
        }
        
        if (bestCol < 0 || bestCol >= board.cols || !board.canDrop(bestCol)) {
            for (int c = 0; c < board.cols; c++) {
                 if (board.canDrop(c)) {
                     bestCol = c;
                     break;
                 }
            }
        }
        
        int movesToWin = -1;
        if (bestScore > 5000000) {
            movesToWin = actual_depth - (bestScore - 10000000); 
        }
        
        return {bestCol, movesToWin};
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
            if (cell == 1)
                std::cout << BOLD << BG_YELLOW << "   " << RESET << "|";
            else if (cell == 2)
                std::cout << BOLD << BG_RED << "   " << RESET << "|";
            else
                std::cout << "   |";
        }
        std::cout << "\n" << sep << "\n";
    }

    std::cout << CYAN << "   ";
    for (int c = 0; c < b.cols; c++) {
        int idx = c + 1;
        if (idx < 10) std::cout << " " << idx << "  ";
        else std::cout << " " << idx << " ";
    }
    std::cout << RESET << "\n\n";
}

void printTitle() {
    std::cout << BOLD << CYAN;
    std::cout << R"(
   ____                            _     _  _
  / ___|___  _ __  _ __   ___  ___| |_  | || |
 | |   / _ \| '_ \| '_ \ / _ \/ __| __| | || |_
 | |__| (_) | | | | | | |  __/ (__| |_  |__   _|
  \____\___/|_| |_|_| |_|\___|\___|\__|    |_|
)" << RESET << "\n";
}

void pauseMs(int ms) {
    std::this_thread::sleep_for(std::chrono::milliseconds(ms));
}

int getNumberInput(const std::string& prompt, int def, int minVal, int maxVal) {
    std::cout << GREEN << prompt << " [" << def << "]: " << RESET;
    std::string line;
    std::getline(std::cin, line);
    if (line.empty()) return def;
    try {
        int val = std::stoi(line);
        return std::max(minVal, std::min(maxVal, val));
    } catch (...) {
        return def;
    }
}

GameSettings getGameSettingsFromUser() {
    GameSettings s;
    std::cout << BOLD << WHITE << "--- Game Configuration ---\n" << RESET;
    s.cols = getNumberInput("Enter Board Width (columns)", 7, 1, 50);
    s.rows = getNumberInput("Enter Board Height (rows) ", 6, 1, 50);
    s.connect_n = getNumberInput("Enter 'N' to win (e.g. 4)", 4, 1, std::max(s.rows, s.cols));

    int defStart = (s.rows > 8 || s.cols > 8) ? 1 : 1;
    int defTurn = (s.rows > 8 || s.cols > 8) ? 2 : 1;

    s.starting_coins = getNumberInput("Starting Coins dropped per player", defStart, 1, 100);
    s.coins_per_turn = getNumberInput("Coins dropped each turn", defTurn, 1, 100);

    std::cout << GREEN << "Enable rotation after each turn? (y/n) [n]: " << RESET;
    std::string line;
    std::getline(std::cin, line);
    if (line == "y" || line == "Y") s.rotate = true;

    return s;
}

int getDifficultyFromUser() {
    return getNumberInput("Select AI difficulty (1=easy ... 7=hard)", 5, 1, 7);
}

int getPlayerInput(const std::string& playerName, int playerId, int cols) {
    const char* color = (playerId == 1) ? YELLOW : RED;
    while (true) {
        std::cout << BOLD << color << playerName << RESET
                  << " - enter column " << CYAN << "(1-" << cols << ")" << RESET
                  << ", " << GREEN << "q" << RESET << "=quit: ";
        std::string line;
        std::getline(std::cin, line);
        if (line == "q" || line == "Q") return -3;
        try {
            int col = std::stoi(line) - 1;
            if (col >= 0 && col < cols) return col;
        } catch (...) {}
        std::cout << RED << "  Invalid input. Try again.\n" << RESET;
    }
}

TurnResolution processTurn(Board& board, bool rotateEnabled) {
    TurnResolution res;

    bool p1Before = board.playerIsWin(1);
    bool p2Before = board.playerIsWin(2);

    if (p1Before || p2Before) {
        res.gameOver = true;
        if (p1Before && !p2Before) res.winner = 1;
        else if (p2Before && !p1Before) res.winner = 2;
        else res.draw = true;
        return res;
    }

    if (rotateEnabled) {
        clearScreen();
        std::cout << CYAN << "Board before rotation:\n" << RESET;
        printBoard(board);
        pauseMs(900);

        board.rotateAnticlockwiseGravity();

        clearScreen();
        std::cout << CYAN << "Board after rotation:\n" << RESET;
        printBoard(board);
        pauseMs(900);

        bool p1After = board.playerIsWin(1);
        bool p2After = board.playerIsWin(2);

        if (p1After || p2After) {
            res.gameOver = true;
            if (p1After && !p2After) res.winner = 1;
            else if (p2After && !p1After) res.winner = 2;
            else res.draw = true;
            return res;
        }
    }

    if (board.isDraw()) {
        res.gameOver = true;
        res.draw = true;
    }

    return res;
}

void playSinglePlayer(int difficulty, const GameSettings& settings) {
    Board board(settings.rows, settings.cols, settings.connect_n);
    int currentId = 1;
    std::string humanName = "You (Yellow)";
    std::string aiName = "AI (Red)";
    
    bool isStartTurn = true;
    std::string aiForecast = "";

    while (true) {
        int dropAmount = isStartTurn ? settings.starting_coins : settings.coins_per_turn;
        
        for (int i = 0; i < dropAmount; i++) {
            clearScreen();
            printBoard(board);
            
            if (currentId == 1 && !aiForecast.empty()) {
                std::cout << aiForecast << "\n";
            }
            
            std::cout << BOLD << WHITE << "Drops remaining this turn: " << (dropAmount - i) << "\n" << RESET;

            if (currentId == 1) {
                int input = getPlayerInput(humanName, 1, board.cols);
                if (input == -3) { std::cout << "\nGoodbye!\n"; return; }
                
                int row = board.drop(currentId, input);
                if (row == -1) {
                    std::cout << RED << "  Column full! Choose another.\n" << RESET;
                    pauseMs(700);
                    i--; // Retake this drop
                    continue;
                }
            } else {
                std::cout << BOLD << RED << aiName << RESET << " is thinking...\n";
                auto moveRes = AI::makeMove(board, difficulty, settings, dropAmount - i);
                int col = moveRes.first;
                int movesToWin = moveRes.second;

                board.drop(currentId, col);
                std::cout << BOLD << RED << aiName << RESET << " played column " << CYAN << (col + 1) << RESET << "\n";
                if (movesToWin != -1 && movesToWin >= 0) {
                    aiForecast = std::string(BOLD) + "\033[35mAI calculation reveals a forced win in " + std::to_string(movesToWin) + " moves!" + RESET;
                } else {
                    aiForecast = "";
                }
                pauseMs(700);
            }

            // Immediately check for win after each drop so we don't overkill
            if (board.playerIsWin(currentId)) break;
            if (board.isFull()) break;
        }

        TurnResolution res = processTurn(board, settings.rotate);
        if (res.gameOver) {
            clearScreen();
            printBoard(board);
            if (res.draw) {
                std::cout << BOLD << WHITE << "\n  --- It's a draw! ---\n\n" << RESET;
            } else if (res.winner == 1) {
                std::cout << BOLD << YELLOW << "\n  *** You win! ***\n\n" << RESET;
            } else {
                std::cout << BOLD << RED << "\n  *** AI wins! ***\n\n" << RESET;
            }
            return;
        }

        currentId = (currentId == 1) ? 2 : 1;
        isStartTurn = false; // Only the very first player gets the start turn amount
    }
}

void playMultiplayer(const GameSettings& settings) {
    Board board(settings.rows, settings.cols, settings.connect_n);
    int currentId = 1;
    std::string p1 = "Player 1 (Yellow)";
    std::string p2 = "Player 2 (Red)";

    std::cout << GREEN << "Enter Player 1 name (or Enter for default): " << RESET;
    std::string name1;
    std::getline(std::cin, name1);
    if (!name1.empty()) p1 = name1 + " (Yellow)";

    std::cout << GREEN << "Enter Player 2 name (or Enter for default): " << RESET;
    std::string name2;
    std::getline(std::cin, name2);
    if (!name2.empty()) p2 = name2 + " (Red)";

    bool isStartTurn = true;

    while (true) {
        std::string name = (currentId == 1) ? p1 : p2;
        int dropAmount = isStartTurn ? settings.starting_coins : settings.coins_per_turn;

        for (int i = 0; i < dropAmount; i++) {
            clearScreen();
            printBoard(board);
            std::cout << BOLD << WHITE << "Drops remaining this turn: " << (dropAmount - i) << "\n" << RESET;

            int input = getPlayerInput(name, currentId, board.cols);
            if (input == -3) { std::cout << "\nGoodbye!\n"; return; }

            int row = board.drop(currentId, input);
            if (row == -1) {
                std::cout << RED << "  Column full! Choose another.\n" << RESET;
                pauseMs(700);
                i--; // Retake
                continue;
            }
            
            if (board.playerIsWin(currentId)) break;
            if (board.isFull()) break;
        }

        TurnResolution res = processTurn(board, settings.rotate);
        if (res.gameOver) {
            clearScreen();
            printBoard(board);
            if (res.draw) {
                std::cout << BOLD << WHITE << "\n  --- It's a draw! ---\n\n" << RESET;
            } else if (res.winner == 1) {
                std::cout << BOLD << YELLOW << "\n  *** " << p1 << " wins! ***\n\n" << RESET;
            } else {
                std::cout << BOLD << RED << "\n  *** " << p2 << " wins! ***\n\n" << RESET;
            }
            return;
        }

        currentId = (currentId == 1) ? 2 : 1;
        isStartTurn = false; // Only the very first player gets the start turn amount
    }
}

int main() {
    while (true) {
        clearScreen();
        printTitle();

        std::cout << BOLD << WHITE << "  Main Menu\n" << RESET;
        std::cout << "  " << CYAN << "1" << RESET << "  Single Player (vs AI)\n";
        std::cout << "  " << CYAN << "2" << RESET << "  Multiplayer (local)\n";
        std::cout << "  " << CYAN << "q" << RESET << "  Quit\n\n";
        std::cout << GREEN << "  Choose: " << RESET;

        std::string choice;
        std::getline(std::cin, choice);

        if (choice == "1") {
            GameSettings settings = getGameSettingsFromUser();
            int diff = getDifficultyFromUser();
            playSinglePlayer(diff, settings);
            std::cout << CYAN << "\nPress Enter to return to menu..." << RESET;
            std::string dummy;
            std::getline(std::cin, dummy);
        } else if (choice == "2") {
            GameSettings settings = getGameSettingsFromUser();
            playMultiplayer(settings);
            std::cout << CYAN << "\nPress Enter to return to menu..." << RESET;
            std::string dummy;
            std::getline(std::cin, dummy);
        } else if (choice == "q" || choice == "Q") {
            std::cout << CYAN << "\nGoodbye!\n\n" << RESET;
            break;
        }
    }
    return 0;
}