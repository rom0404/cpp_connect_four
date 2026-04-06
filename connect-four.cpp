/*
 * Connect Four - TUI Game
 * Ported from Unity C# scripts (Board.cs, Player.cs, Move.cs)
 * Supports: Single Player (vs Minimax AI) and Local Multiplayer
 *
 * Compile: g++ -O2 -o connect_four connect_four.cpp
 * Run:     ./connect_four
 */

#include <iostream>
#include <vector>
#include <stack>
#include <string>
#include <limits>
#include <algorithm>
#include <cstdlib>

// 
// ANSI color codes for a prettier TUI
// 
#define RESET   "\033[0m"
#define BOLD    "\033[1m"
#define RED     "\033[31m"
#define YELLOW  "\033[33m"
#define CYAN    "\033[36m"
#define WHITE   "\033[97m"
#define GREEN   "\033[32m"
#define MAGENTA "\033[35m"
#define BG_BLUE "\033[44m"

// 
// Move struct (from Move.cs)
// 
struct Move {
    int row, col, id;
    Move(int r, int c, int i) : row(r), col(c), id(i) {}
};

// 
// Board class (ported from Board.cs)
// 
class Board {
public:
    int grid[7][7];
    std::stack<Move> moves;
    std::stack<Move> undoedMoves;

    Board() { reset(); }

    void reset() {
        for (int r = 0; r < 7; r++)
            for (int c = 0; c < 7; c++)
                grid[r][c] = 0;
        while (!moves.empty()) moves.pop();
        while (!undoedMoves.empty()) undoedMoves.pop();
    }

    bool canDrop(int col) const {
        return col >= 0 && col < 7 && grid[0][col] == 0;
    }

    // Returns row where piece landed, or -1
    int drop(int id, int col) {
        if (!canDrop(col)) return -1;
        for (int r = 6; r >= 0; r--) {
            if (grid[r][col] == 0) {
                grid[r][col] = id;
                moves.push(Move(r, col, id));
                clearUndoedMoves();
                return r;
            }
        }
        return -1;
    }

    // Full win check from a specific cell (from Board.cs IsWin)
    bool isWin(int row, int col) const {
        int color = grid[row][col];
        if (color == 0) return false;

        // Vertical
        if (row + 3 < 7 &&
            grid[row+1][col] == color &&
            grid[row+2][col] == color &&
            grid[row+3][col] == color) return true;

        // Diagonal y=x (down-right)
        if (row+3 < 7 && col+3 < 7 &&
            grid[row+1][col+1] == color &&
            grid[row+2][col+2] == color &&
            grid[row+3][col+3] == color) return true;

        if (row+2 < 7 && col+2 < 7 && row-1 >= 0 && col-1 >= 0 &&
            grid[row+2][col+2] == color &&
            grid[row+1][col+1] == color &&
            grid[row-1][col-1] == color) return true;

        if (row+1 < 7 && col+1 < 7 && row-2 >= 0 && col-2 >= 0 &&
            grid[row-2][col-2] == color &&
            grid[row+1][col+1] == color &&
            grid[row-1][col-1] == color) return true;

        if (row-3 >= 0 && col-3 >= 0 &&
            grid[row-1][col-1] == color &&
            grid[row-2][col-2] == color &&
            grid[row-3][col-3] == color) return true;

        // Diagonal y=-x (down-left)
        if (row+3 < 7 && col-3 >= 0 &&
            grid[row+1][col-1] == color &&
            grid[row+2][col-2] == color &&
            grid[row+3][col-3] == color) return true;

        if (row-1 >= 0 && col+1 < 7 && row+2 < 7 && col-2 >= 0 &&
            grid[row+2][col-2] == color &&
            grid[row+1][col-1] == color &&
            grid[row-1][col+1] == color) return true;

        if (row-2 >= 0 && col+2 < 7 && row+1 < 7 && col-1 >= 0 &&
            grid[row-2][col+2] == color &&
            grid[row-1][col+1] == color &&
            grid[row+1][col-1] == color) return true;

        if (row-3 >= 0 && col+3 < 7 &&
            grid[row-1][col+1] == color &&
            grid[row-2][col+2] == color &&
            grid[row-3][col+3] == color) return true;

        // Horizontal
        if (col+3 < 7 &&
            grid[row][col+1] == color &&
            grid[row][col+2] == color &&
            grid[row][col+3] == color) return true;

        if (col-1 >= 0 && col+2 < 7 &&
            grid[row][col-1] == color &&
            grid[row][col+1] == color &&
            grid[row][col+2] == color) return true;

        if (col-2 >= 0 && col+1 < 7 &&
            grid[row][col-1] == color &&
            grid[row][col-2] == color &&
            grid[row][col+1] == color) return true;

        if (col-3 >= 0 &&
            grid[row][col-1] == color &&
            grid[row][col-2] == color &&
            grid[row][col-3] == color) return true;

        return false;
    }

    // Full board scan win (from Board.cs PlayerIsWin)
    bool playerIsWin(int id) const {
        // Horizontal
        for (int r = 0; r < 7; r++)
            for (int c = 0; c < 4; c++)
                if (grid[r][c]==id && grid[r][c+1]==id && grid[r][c+2]==id && grid[r][c+3]==id)
                    return true;
        // Vertical
        for (int c = 0; c < 7; c++)
            for (int r = 0; r < 4; r++)
                if (grid[r][c]==id && grid[r+1][c]==id && grid[r+2][c]==id && grid[r+3][c]==id)
                    return true;
        // Diagonal down-right
        for (int r = 0; r < 4; r++)
            for (int c = 0; c < 4; c++)
                if (grid[r][c]==id && grid[r+1][c+1]==id && grid[r+2][c+2]==id && grid[r+3][c+3]==id)
                    return true;
        // Diagonal up-right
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

    int undo() {
        if (moves.empty()) return -1;
        Move last = moves.top(); moves.pop();
        grid[last.row][last.col] = 0;
        undoedMoves.push(last);
        return last.id; // return whose move was undone
    }

    int redo() {
        if (undoedMoves.empty()) return -1;
        Move last = undoedMoves.top(); undoedMoves.pop();
        grid[last.row][last.col] = last.id;
        moves.push(last);
        return last.id;
    }

    void clearUndoedMoves() {
        while (!undoedMoves.empty()) undoedMoves.pop();
    }

    Board clone() const {
        Board b;
        for (int r = 0; r < 7; r++)
            for (int c = 0; c < 7; c++)
                b.grid[r][c] = grid[r][c];
        return b;
    }
};

// 
// AI (ported from Player.cs)
// 
namespace AI {

    int evaluateWindow(int window[4], int piece) {
        int score = 0;
        int opp = (piece == 1) ? 2 : 1;
        int countPiece = 0, countOpp = 0, countEmpty = 0;
        for (int i = 0; i < 4; i++) {
            if (window[i] == piece)      countPiece++;
            else if (window[i] == opp)   countOpp++;
            else                         countEmpty++;
        }
        if (countPiece == 4)                    score += 100;
        else if (countPiece == 3 && countEmpty == 1) score += 5;
        else if (countPiece == 2 && countEmpty == 2) score += 2;
        if (countOpp == 3 && countEmpty == 1)   score -= 4;
        return score;
    }

    int evaluateBoard(const Board& b) {
        int score = 0;
        const int (*board)[7] = b.grid;

        // Center preference
        int centerCount = 0;
        for (int r = 0; r < 7; r++)
            if (board[r][3] == 2) centerCount++;
        score += centerCount * 6;

        // Horizontal
        for (int r = 0; r < 7; r++)
            for (int c = 0; c < 4; c++) {
                int w[4] = {board[r][c], board[r][c+1], board[r][c+2], board[r][c+3]};
                score += evaluateWindow(w, 2);
                score -= evaluateWindow(w, 1);
            }

        // Vertical
        for (int c = 0; c < 7; c++)
            for (int r = 0; r < 4; r++) {
                int w[4] = {board[r][c], board[r+1][c], board[r+2][c], board[r+3][c]};
                score += evaluateWindow(w, 2);
                score -= evaluateWindow(w, 1);
            }

        // Diagonal down-right
        for (int r = 0; r < 4; r++)
            for (int c = 0; c < 4; c++) {
                int w[4] = {board[r][c], board[r+1][c+1], board[r+2][c+2], board[r+3][c+3]};
                score += evaluateWindow(w, 2);
                score -= evaluateWindow(w, 1);
            }

        // Diagonal up-right
        for (int r = 3; r < 7; r++)
            for (int c = 0; c < 4; c++) {
                int w[4] = {board[r][c], board[r-1][c+1], board[r-2][c+2], board[r-3][c+3]};
                score += evaluateWindow(w, 2);
                score -= evaluateWindow(w, 1);
            }

        return score;
    }

    int minimax(Board board, int depth, bool maximizing, int alpha, int beta) {
        if (board.playerIsWin(2)) return 1000 + depth;
        if (board.playerIsWin(1)) return -1000 - depth;
        if (board.isFull() || depth == 0) return evaluateBoard(board);

        if (maximizing) {
            int maxEval = std::numeric_limits<int>::min();
            for (int c = 0; c < 7; c++) {
                if (!board.canDrop(c)) continue;
                Board copy = board.clone();
                copy.drop(2, c);
                int eval = minimax(copy, depth - 1, false, alpha, beta);
                maxEval = std::max(maxEval, eval);
                alpha   = std::max(alpha, eval);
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
                beta    = std::min(beta, eval);
                if (beta <= alpha) break;
            }
            return minEval;
        }
    }

    int makeMove(Board& board, int difficulty) {
        int bestScore = std::numeric_limits<int>::min();
        int bestCol = 3; // fallback center

        for (int c = 0; c < 7; c++) {
            if (!board.canDrop(c)) continue;
            Board copy = board.clone();
            copy.drop(2, c);
            int score = minimax(copy, difficulty - 1, false,
                                std::numeric_limits<int>::min(),
                                std::numeric_limits<int>::max());
            if (score > bestScore) {
                bestScore = score;
                bestCol   = c;
            }
        }
        return bestCol;
    }
}

// 
// TUI rendering
// 
void clearScreen() {
#ifdef _WIN32
    system("cls");
#else
    std::cout << "\033[2J\033[H";
#endif
}

void printBoard(const Board& b) {
    // BG colors for coins (highlighted space = solid block feel)
    // Yellow coin: bright yellow background, Red coin: bright red background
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
                std::cout << BOLD << BG_RED    << "   " << RESET << "|";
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

// Returns column 0-6, or -1 for undo, -2 for redo, -3 for quit
int getPlayerInput(const std::string& playerName, int playerId) {
    const char* color = (playerId == 1) ? YELLOW : RED;
    while (true) {
        std::cout << BOLD << color << playerName << RESET
                  << " - enter column " << CYAN << "(1-7)" << RESET
                  << ", " << MAGENTA << "u" << RESET << "=undo, "
                  << MAGENTA << "r" << RESET << "=redo, "
                  << MAGENTA << "q" << RESET << "=quit: ";
        std::string line;
        std::getline(std::cin, line);
        if (line == "q" || line == "Q") return -3;
        if (line == "u" || line == "U") return -1;
        if (line == "r" || line == "R") return -2;
        try {
            int col = std::stoi(line) - 1; // convert 1-based to 0-based
            if (col >= 0 && col < 7) return col;
        } catch (...) {}
        std::cout << RED << "  Invalid input. Try again.\n" << RESET;
    }
}

// 
// Game loops
// 
void playSinglePlayer(int difficulty) {
    Board board;
    int currentId = 1; // 1 = human (Yellow), 2 = AI (Red)
    std::string humanName = "You (Yellow)";
    std::string aiName    = "AI (Red)";

    while (true) {
        clearScreen();
        printBoard(board);

        if (currentId == 1) {
            // Human turn
            int input = getPlayerInput(humanName, 1);

            if (input == -3) { // quit
                std::cout << CYAN << "\nGoodbye!\n" << RESET;
                return;
            }
            if (input == -1) { // undo (undo 2 moves: AI + human)
                int r1 = board.undo();
                int r2 = board.undo();
                if (r1 == -1 && r2 == -1)
                    std::cout << RED << "  Nothing to undo.\n" << RESET;
                continue;
            }
            if (input == -2) { // redo (redo 2 moves)
                int r1 = board.redo();
                int r2 = board.redo();
                if (r1 == -1 && r2 == -1)
                    std::cout << RED << "  Nothing to redo.\n" << RESET;
                continue;
            }

            int row = board.drop(currentId, input);
            if (row == -1) {
                std::cout << RED << "  Column full! Choose another.\n" << RESET;
                continue;
            }

            if (board.isWin(row, input)) {
                clearScreen(); printBoard(board);
                std::cout << BOLD << YELLOW << "\n  *** You win! Congratulations! ***\n\n" << RESET;
                return;
            }
            if (board.isDraw()) {
                clearScreen(); printBoard(board);
                std::cout << BOLD << WHITE << "\n  --- It's a draw! ---\n\n" << RESET;
                return;
            }
            currentId = 2;

        } else {
            // AI turn
            std::cout << BOLD << RED << aiName << RESET << " is thinking...\n";
            int col = AI::makeMove(board, difficulty);
            int row = board.drop(currentId, col);

            std::cout << BOLD << RED << aiName << RESET
                      << " played column " << CYAN << (col + 1) << RESET << "\n";

            if (board.isWin(row, col)) {
                clearScreen(); printBoard(board);
                std::cout << BOLD << RED << "\n  *** AI wins! Better luck next time. ***\n\n" << RESET;
                return;
            }
            if (board.isDraw()) {
                clearScreen(); printBoard(board);
                std::cout << BOLD << WHITE << "\n  --- It's a draw! ---\n\n" << RESET;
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

    // Optional: custom names
    std::cout << GREEN << "Enter Player 1 name (or Enter for default): " << RESET;
    std::string name1; std::getline(std::cin, name1);
    if (!name1.empty()) p1 = name1 + " (Yellow)";

    std::cout << GREEN << "Enter Player 2 name (or Enter for default): " << RESET;
    std::string name2; std::getline(std::cin, name2);
    if (!name2.empty()) p2 = name2 + " (Red)";

    while (true) {
        clearScreen();
        printBoard(board);

        std::string& name = (currentId == 1) ? p1 : p2;
        int input = getPlayerInput(name, currentId);

        if (input == -3) {
            std::cout << CYAN << "\nGoodbye!\n" << RESET;
            return;
        }
        if (input == -1) {
            if (board.undo() == -1)
                std::cout << RED << "  Nothing to undo.\n" << RESET;
            else
                currentId = (currentId == 1) ? 2 : 1;
            continue;
        }
        if (input == -2) {
            if (board.redo() == -1)
                std::cout << RED << "  Nothing to redo.\n" << RESET;
            else
                currentId = (currentId == 1) ? 2 : 1;
            continue;
        }

        int row = board.drop(currentId, input);
        if (row == -1) {
            std::cout << RED << "  Column full! Choose another.\n" << RESET;
            continue;
        }

        if (board.isWin(row, input)) {
            clearScreen(); printBoard(board);
            const char* wc = (currentId == 1) ? YELLOW : RED;
            std::cout << BOLD << wc << "\n  *** " << name << " wins!\n\n" << RESET;
            return;
        }
        if (board.isDraw()) {
            clearScreen(); printBoard(board);
            std::cout << BOLD << WHITE << "\n  --- It's a draw! ---\n\n" << RESET;
            return;
        }

        currentId = (currentId == 1) ? 2 : 1;
    }
}

// 
// Main menu
// 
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
            std::cin.ignore(std::numeric_limits<std::streamsize>::max(), '\n');
        } else if (choice == "2") {
            playMultiplayer();
            std::cout << CYAN << "\nPress Enter to return to menu..." << RESET;
            std::cin.ignore(std::numeric_limits<std::streamsize>::max(), '\n');
        } else if (choice == "q" || choice == "Q") {
            std::cout << CYAN << "\nGoodbye!\n\n" << RESET;
            break;
        }
    }
    return 0;
}