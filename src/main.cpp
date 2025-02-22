#include <iostream>
#include <cstdlib>
#include <ctime>
using namespace std;
bool isSafe(int arr[9][9], int row, int col, int num) {   // We first check row and column
	for (int x = 0; x < 9; x++) {
		if (arr[row][x] == num) return false; // Check row
		if (arr[x][col] == num) return false; // Check column
	}

	// see what subgrid we're at to check
	int startRow = row - (row % 3);
	int startCol = col - (col % 3);

	// Check 3x3 subgrid
	for (int i = 0; i < 3; i++) {
		for (int j = 0; j < 3; j++) {
			if (arr[startRow + i][startCol + j] == num) return false;
		}
	}
	return true; 
}
		int main() 
		{
			srand(time(0));
			int arrAnswer[9][9]; // define 9x9 array.

			for (int i = 0; i < 9; i++) // loop to assign initial numbers baby.
			{
				for (int j = 0; j < 9; j++)
				{
					arrAnswer[i][j] = 0;
				}
			}
			for (int i = 0; i < 9; i++) // loop to generate random numbers baby.
			{

				for (int j = 0; j < 9; j++)
				{
					int randN = rand() % 9 + 1; // define random num generation.

					arrAnswer[i][j] = randN;
				}
			}
			return 0;

		}
