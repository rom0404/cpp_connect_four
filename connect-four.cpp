/*
 * Connect Four - TUI Game
 * Rotates board 90 degrees anticlockwise after each turn
 *
 * Compile: g++ -O2 -std=c++11 -o connect_four connect_four.cpp
 * Run:     ./connect_four
 */

#include <iostream>
#include <string>
#include <limits>
#include <algorithm>
#include <cstdlib>
#include <thread>
#include <chrono>

#define RESET   "\033[0m"
#define BOLD    "\033[1m"
#define RED     "\033[31m"
#define YELLOW  "\033[33m"
#define CYAN    "\033[36m"
#define WHITE   "\033[97m"
#define GREEN   "\033[32m"

class Board {
public:
    int grid[7][7];

    Board() { reset(); }

    void reset() {
        for (int r = 0; r < 7; r++)
            for (int c = 0; c < 7; c++)
                grid[r][c] = 0;
    }

    bool canDrop(int col) const {
        return col >= 0 && col < 7 && grid[0][col] == 0;
    }

    int drop(int id, int col) {
        if (!canDrop(col)) return -1;
        for (int r = 6; r >= 0; r--) {
            if (grid[r][col] == 0) {
                grid[r][col] = id;
                return r;
            }
        }
        return -1;
    }

    int dropNoHistory(int id, int col) {
        if (!canDrop(col)) return -1;
        for (int r = 6; r >= 0; r--) {
            if (grid[r][col] == 0) {
                grid[r][col] = id;
                return r;
            }
        }
        return -1;
    }

    bool playerIsWin(int id) const {
        for (int r = 0; r < 7; r++)
            for (int c = 0; c < 4; c++)
                if (grid[r][c]==id && grid[r][c+1]==id && grid[r][c+2]==id && grid[r][c+3]==id)
                    return true;

        for (int c = 0; c < 7; c++)
            for (int r = 0; r < 4; r++)
                if (grid[r][c]==id && grid[r+1][c]==id && grid[r+2][c]==id && grid[r+3][c]==id)
                    return true;

        for (int r = 0; r < 4; r++)
            for (int c = 0; c < 4; c++)
                if (grid[r][c]==id && grid[r+1][c+1]==id && grid[r+2][c+2]==id && grid[r+3][c+3]==id)
                    return true;

        for (int r = 3; r < 7; r++)
            for (int c = 0; c < 4; c++)
                if (grid[r][c]==id && grid[r-1][c+1]==id && grid[r-2][c+2]==id && grid[r-3][c+3]==id)
                    return true;

        return false;
    }

    bool isDraw() const {
        for (int c = 0; c < 7; c++)
            if (canDrop(c)) return false;
        return true;
    }

    bool isFull() const { return isDraw(); }

    Board clone() const {
        Board b;
        for (int r = 0; r < 7; r++)
            for (int c = 0; c < 7; c++)
                b.grid[r][c] = grid[r][c];
        return b;
    }

    // Rotate 90 degrees anticlockwise with gravity simulation.
    // For every old cell (r, c), if it contains a coin,
    // drop that coin into column = 6 - r.
    void rotateAnticlockwiseGravity() {
        int old[7][7];

        for (int r = 0; r < 7; r++)
            for (int c = 0; c < 7; c++)
                old[r][c] = grid[r][c];

        for (int r = 0; r < 7; r++)
            for (int c = 0; c < 7; c++)
                grid[r][c] = 0;

        // IMPORTANT:
        // scan old grid row by row, left to right
        for (int r = 0; r < 7; r++) {
            for (int c = 0; c < 7; c++) {
                if (old[r][c] != 0) {
                    int targetCol = r;   // reverse of old row number
                    dropNoHistory(old[r][c], targetCol);
                }
            }
        }
    }
};

struct TurnResolution {
    bool gameOver = false;
    int winner = 0; // 0 none, 1 yellow, 2 red
    bool draw = false;
};

namespace AI {

    int evaluateWindow(int window[4], int piece) {
        int score = 0;
        int opp = (piece == 1) ? 2 : 1;
        int countPiece = 0, countOpp = 0, countEmpty = 0;

        for (int i = 0; i < 4; i++) {
            if (window[i] == piece) countPiece++;
            else if (window[i] == opp) countOpp++;
            else countEmpty++;
        }

        if (countPiece == 4) score += 100;
        else if (countPiece == 3 && countEmpty == 1) score += 5;
        else if (countPiece == 2 && countEmpty == 2) score += 2;

        if (countOpp == 3 && countEmpty == 1) score -= 4;

        return score;
    }

    int evaluateBoard(const Board& b) {
        int score = 0;
        const int (*board)[7] = b.grid;

        int centerCount = 0;
        for (int r = 0; r < 7; r++)
            if (board[r][3] == 2) centerCount++;
        score += centerCount * 6;

        for (int r = 0; r < 7; r++)
            for (int c = 0; c < 4; c++) {
                int w[4] = {board[r][c], board[r][c+1], board[r][c+2], board[r][c+3]};
                score += evaluateWindow(w, 2);
                score -= evaluateWindow(w, 1);
            }

        for (int c = 0; c < 7; c++)
            for (int r = 0; r < 4; r++) {
                int w[4] = {board[r][c], board[r+1][c], board[r+2][c], board[r+3][c]};
                score += evaluateWindow(w, 2);
                score -= evaluateWindow(w, 1);
            }

        for (int r = 0; r < 4; r++)
            for (int c = 0; c < 4; c++) {
                int w[4] = {board[r][c], board[r+1][c+1], board[r+2][c+2], board[r+3][c+3]};
                score += evaluateWindow(w, 2);
                score -= evaluateWindow(w, 1);
            }

        for (int r = 3; r < 7; r++)
            for (int c = 0; c < 4; c++) {
                int w[4] = {board[r][c], board[r-1][c+1], board[r-2][c+2], board[r-3][c+3]};
                score += evaluateWindow(w, 2);
                score -= evaluateWindow(w, 1);
            }

        return score;
    }

    int scorePositionAfterTurn(Board board, int depth) {
        bool aiBefore = board.playerIsWin(2);
        bool humanBefore = board.playerIsWin(1);

        if (aiBefore && !humanBefore) return 100000 + depth;
        if (humanBefore && !aiBefore) return -100000 - depth;
        if (aiBefore && humanBefore) return 0;

        board.rotateAnticlockwiseGravity();

        bool aiAfter = board.playerIsWin(2);
        bool humanAfter = board.playerIsWin(1);

        if (aiAfter && !humanAfter) return 90000 + depth;
        if (humanAfter && !aiAfter) return -90000 - depth;
        if (aiAfter && humanAfter) return 0;

        if (depth == 0 || board.isFull())
            return evaluateBoard(board);

        return 123456789; // sentinel = nonterminal
    }

    int minimax(Board board, int depth, bool maximizing, int alpha, int beta) {
        int scored = scorePositionAfterTurn(board, depth);
        if (scored != 123456789) return scored;

        board.rotateAnticlockwiseGravity();

        if (maximizing) {
            int maxEval = std::numeric_limits<int>::min();
            for (int c = 0; c < 7; c++) {
                if (!board.canDrop(c)) continue;
                Board copy = board.clone();
                copy.drop(2, c);
                int eval = minimax(copy, depth - 1, false, alpha, beta);
                maxEval = std::max(maxEval, eval);
                alpha = std::max(alpha, eval);
                if (beta <= alpha) break;
            }
            return maxEval;
        } else {
            int minEval = std::numeric_limits<int>::max();
            for (int c = 0; c < 7; c++) {
                if (!board.canDrop(c)) continue;
                Board copy = board.clone();
                copy.drop(1, c);
                int eval = minimax(copy, depth - 1, true, alpha, beta);
                minEval = std::min(minEval, eval);
                beta = std::min(beta, eval);
                if (beta <= alpha) break;
            }
            return minEval;
        }
    }

    int makeMove(Board& board, int difficulty) {
        int bestScore = std::numeric_limits<int>::min();
        int bestCol = 3;

        for (int c = 0; c < 7; c++) {
            if (!board.canDrop(c)) continue;
            Board copy = board.clone();
            copy.drop(2, c);
            int score = minimax(
                copy,
                difficulty - 1,
                false,
                std::numeric_limits<int>::min(),
                std::numeric_limits<int>::max()
            );
            if (score > bestScore) {
                bestScore = score;
                bestCol = c;
            }
        }
        return bestCol;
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

    const std::string SEP = "  +---+---+---+---+---+---+---+";

    std::cout << "\n" << SEP << "\n";
    for (int r = 0; r < 7; r++) {
        std::cout << "  |";
        for (int c = 0; c < 7; c++) {
            int cell = b.grid[r][c];
            if (cell == 1)
                std::cout << BOLD << BG_YELLOW << "   " << RESET << "|";
            else if (cell == 2)
                std::cout << BOLD << BG_RED << "   " << RESET << "|";
            else
                std::cout << "   |";
        }
        std::cout << "\n" << SEP << "\n";
    }
    std::cout << CYAN << "    1   2   3   4   5   6   7  " << RESET << "\n\n";
}

void printTitle() {
    std::cout << BOLD << CYAN;
    std::cout << R"(
   ____                            _     _  _
  / ___|___  _ __  _ __   ___  ___| |_  | || |
 | |   / _ \| '_ \| '_ \ / _ \/ __| __| | || |_
 | |__| (_) | | | | | | |  __/ (__| |_  |__   _|
  \____\___/|_| |_|_| |_|\___|\___|\__|    |_|

)" << RESET;
}

void pauseMs(int ms) {
    std::this_thread::sleep_for(std::chrono::milliseconds(ms));
}

int getDifficultyFromUser() {
    int d = 5;
    std::cout << GREEN << "Select difficulty (1 = easy ... 7 = hard) [default 5]: " << RESET;
    std::string line;
    std::getline(std::cin, line);
    if (!line.empty()) {
        try { d = std::stoi(line); } catch (...) {}
        d = std::max(1, std::min(7, d));
    }
    return d;
}

// Returns column 0-6, or -3 for quit
int getPlayerInput(const std::string& playerName, int playerId) {
    const char* color = (playerId == 1) ? YELLOW : RED;
    while (true) {
        std::cout << BOLD << color << playerName << RESET
                  << " - enter column " << CYAN << "(1-7)" << RESET
                  << ", " << GREEN << "q" << RESET << "=quit: ";
        std::string line;
        std::getline(std::cin, line);
        if (line == "q" || line == "Q") return -3;
        try {
            int col = std::stoi(line) - 1;
            if (col >= 0 && col < 7) return col;
        } catch (...) {}
        std::cout << RED << "  Invalid input. Try again.\n" << RESET;
    }
}

TurnResolution processTurnWithRotation(Board& board) {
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

    clearScreen();
    std::cout << CYAN << "Board before rotation:\n" << RESET;
    printBoard(board);
    pauseMs(900);

    board.rotateAnticlockwiseGravity();

    clearScreen();
    std::cout << CYAN << "Board after 90-degree anticlockwise rotation:\n" << RESET;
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

    if (board.isDraw()) {
        res.gameOver = true;
        res.draw = true;
    }

    return res;
}

void playSinglePlayer(int difficulty) {
    Board board;
    int currentId = 1;
    std::string humanName = "You (Yellow)";
    std::string aiName = "AI (Red)";

    while (true) {
        clearScreen();
        printBoard(board);

        if (currentId == 1) {
            int input = getPlayerInput(humanName, 1);

            if (input == -3) {
                std::cout << CYAN << "\nGoodbye!\n" << RESET;
                return;
            }

            int row = board.drop(currentId, input);
            if (row == -1) {
                std::cout << RED << "  Column full! Choose another.\n" << RESET;
                pauseMs(700);
                continue;
            }

            (void)row;

            TurnResolution res = processTurnWithRotation(board);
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

            currentId = 2;
        } else {
            clearScreen();
            printBoard(board);
            std::cout << BOLD << RED << aiName << RESET << " is thinking...\n";
            pauseMs(500);

            int col = AI::makeMove(board, difficulty);
            int row = board.drop(currentId, col);
            (void)row;

            clearScreen();
            printBoard(board);
            std::cout << BOLD << RED << aiName << RESET
                      << " played column " << CYAN << (col + 1) << RESET << "\n";
            pauseMs(700);

            TurnResolution res = processTurnWithRotation(board);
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

            currentId = 1;
        }
    }
}

void playMultiplayer() {
    Board board;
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

    while (true) {
        clearScreen();
        printBoard(board);

        std::string name = (currentId == 1) ? p1 : p2;
        int input = getPlayerInput(name, currentId);

        if (input == -3) {
            std::cout << CYAN << "\nGoodbye!\n" << RESET;
            return;
        }

        int row = board.drop(currentId, input);
        if (row == -1) {
            std::cout << RED << "  Column full! Choose another.\n" << RESET;
            pauseMs(700);
            continue;
        }

        (void)row;

        TurnResolution res = processTurnWithRotation(board);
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
            int diff = getDifficultyFromUser();
            playSinglePlayer(diff);
            std::cout << CYAN << "\nPress Enter to return to menu..." << RESET;
            std::string dummy;
            std::getline(std::cin, dummy);
        } else if (choice == "2") {
            playMultiplayer();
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