#include <iostream>
#include <cassert>

const int MAX_COLS = 7;
const int MAX_ROWS = 7;
const int CONNECT_N = 4;

class Board {
public:
    int rows, cols;
    int grid[MAX_ROWS][MAX_COLS];

    Board(int r = 7, int c = 7) : rows(r), cols(c) {
        reset();
    }

    void reset() {
        for (int r = 0; r < MAX_ROWS; r++)
            for (int c = 0; c < MAX_COLS; c++)
                grid[r][c] = 0;
    }

    bool canDrop(int col) const {
        return col >= 0 && col < cols && grid[0][col] == 0;
    }

    int dropNoHistory(int id, int col) {
        if (col < 0 || col >= cols) return -1;
        for (int r = rows - 1; r >= 0; r--) {
            if (grid[r][col] == 0) {
                grid[r][col] = id;
                return r;
            }
        }
        return -1;
    }

    void rotateAnticlockwiseGravity() {
        int old[MAX_ROWS][MAX_COLS];
        int oldRows = rows;
        int oldCols = cols;

        for (int r = 0; r < MAX_ROWS; r++)
            for (int c = 0; c < MAX_COLS; c++)
                old[r][c] = grid[r][c];

        reset();
        rows = oldCols;
        cols = oldRows;

        for (int r = 0; r < oldRows; r++) {
            for (int c = 0; c < oldCols; c++) {
                if (old[r][c] != 0) {
                    int targetCol = r;
                    dropNoHistory(old[r][c], targetCol);
                }
            }
        }
    }

    void print() {
        std::cout << "Dimensions: " << rows << " rows x " << cols << " cols\n";
        for (int r = 0; r < rows; r++) {
            for (int c = 0; c < cols; c++) {
                std::cout << grid[r][c] << " ";
            }
            std::cout << "\n";
        }
        std::cout << "---\n";
    }
};

int main() {
    // 7 columns x 6 rows (Wait, Board(r, c) so rows=6, cols=7)
    Board b(6, 7);
    
    // Put a piece in column 6, row 5 (bottom right)
    b.grid[5][6] = 1;
    std::cout << "Initial board:\n";
    b.print();
    
    b.rotateAnticlockwiseGravity();
    std::cout << "After rotation 1:\n";
    b.print();
    
    // Check if column 6 is reachable in a 6-wide board (should not be)
    if (b.dropNoHistory(2, 6) == -1) {
        std::cout << "Correct: Cannot drop in column 6 after rotating to 6-wide.\n";
    } else {
        std::cout << "Error: Can still drop in column 6!\n";
    }
    
    b.rotateAnticlockwiseGravity();
    std::cout << "After rotation 2:\n";
    b.print();
    
    // Now it should be back to 7 wide
    if (b.dropNoHistory(2, 6) != -1) {
        std::cout << "Correct: Can drop in column 6 after rotating back to 7-wide.\n";
    } else {
        std::cout << "Error: Cannot drop in column 6!\n";
    }
    b.print();

    return 0;
}
