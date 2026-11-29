#pragma once
#include <string>

// Sprint 4: DP strategy brain. Ints only, so it knows nothing about Card/Actor.
// total = best hand total, soft = an ace is counting as 11 right now.
// up = dealer face-up card value: 2..10, ace = 11.

// in: up -> out: odds the dealer ends on 17,18,19,20,21,bust (6 numbers, sums to 1)
void dealerOdds(int up, double out[6]);

// in: player total + soft + up -> out: expected score of standing now (win=+1, push=0, lose=-1)
double standScore(int total, int up);

// in: player total + soft + up -> out: expected score playing perfectly from here
double bestScore(int total, bool soft, int up);

// in: player total + soft + up -> out: 'H' or 'S', the table cell
char bestMove(int total, bool soft, int up);

// in: player total + soft + up -> out: one tip line for the UI
std::string hintLine(int total, bool soft, int up);

// in: nothing -> out: the whole strategy table printed (hard + soft)
void printStrategyTable();
