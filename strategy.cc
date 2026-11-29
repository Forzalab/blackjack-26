#include "bits/stdc++.h"
#include "strategy.h"
using namespace std;

// ---------- the deck model ----------
// never-ending deck: each rank 1/13, ten-value (10 J Q K) 4/13. ace = 11 here.
const int    CARD_VALUES[10] = {2, 3, 4, 5, 6, 7, 8, 9, 10, 11};
const double CARD_ODDS[10]   = {1/13.0, 1/13.0, 1/13.0, 1/13.0, 1/13.0,
                                1/13.0, 1/13.0, 1/13.0, 4/13.0, 1/13.0};
const int MAX_TOTAL  = 32;   // biggest total we can ever see (21 + 11)
const int OUTCOMES   = 6;    // dealer ends on 17,18,19,20,21 or bust
const int BUST_SLOT  = 5;

// in: total, soft, next card value -> out: new total + soft (ace drops 11 -> 1 when it would bust)
void addCard(int& total, bool& soft, int v) {
    if (v == 11 && total + 11 <= 21) { total += 11; soft = true; }
    else if (v == 11)                { total += 1; }
    else                             { total += v; }
    if (total > 21 && soft)          { total -= 10; soft = false; }
}

// ---------- dealer: a Markov chain over (total, soft) ----------
array<double, OUTCOMES> dealerMemo[MAX_TOTAL][2];
bool dealerSeen[MAX_TOTAL][2];

// in: dealer total + soft -> out: odds of each final outcome (memo: same box = same answer)
array<double, OUTCOMES> dealerFrom(int total, bool soft) {
    array<double, OUTCOMES> res{};
    if (total > 21)  { res[BUST_SLOT] = 1; return res; }
    if (total >= 17) { res[total - 17] = 1; return res; }   // stands on soft 17 too, same as dealerTurn
    if (dealerSeen[total][soft]) return dealerMemo[total][soft];
    for (int i = 0; i < 10; i++) {
        int t = total; bool s = soft;
        addCard(t, s, CARD_VALUES[i]);
        array<double, OUTCOMES> sub = dealerFrom(t, s);
        for (int k = 0; k < OUTCOMES; k++) res[k] += CARD_ODDS[i] * sub[k];
    }
    dealerSeen[total][soft] = true;
    dealerMemo[total][soft] = res;
    return res;
}

void dealerOdds(int up, double out[6]) {
    array<double, OUTCOMES> res = dealerFrom(up, up == 11);
    for (int k = 0; k < OUTCOMES; k++) out[k] = res[k];
}

// ---------- player ----------
double standScore(int total, int up) {
    if (total > 21) return -1;
    double d[OUTCOMES];
    dealerOdds(up, d);
    double score = d[BUST_SLOT];                       // dealer busts: we win
    for (int k = 0; k < 5; k++) {
        int dealerTotal = 17 + k;
        if (total > dealerTotal) score += d[k];
        if (total < dealerTotal) score -= d[k];        // equal = push = 0
    }
    return score;
}

double bestMemo[MAX_TOTAL][2][12];
bool bestSeen[MAX_TOTAL][2][12];

// in: player total + soft + up -> out: hit score (average over the next card)
double hitScore(int total, bool soft, int up) {
    double score = 0;
    for (int i = 0; i < 10; i++) {
        int t = total; bool s = soft;
        addCard(t, s, CARD_VALUES[i]);
        score += CARD_ODDS[i] * bestScore(t, s, up);
    }
    return score;
}

double bestScore(int total, bool soft, int up) {
    if (total > 21) return -1;
    if (bestSeen[total][soft][up]) return bestMemo[total][soft][up];
    double best = standScore(total, up);
    if (total < 21) best = max(best, hitScore(total, soft, up));
    bestSeen[total][soft][up] = true;
    bestMemo[total][soft][up] = best;
    return best;
}

char bestMove(int total, bool soft, int up) {
    if (total >= 21) return 'S';
    return hitScore(total, soft, up) > standScore(total, up) ? 'H' : 'S';
}

// ---------- UI text ----------
string hintLine(int total, bool soft, int up) {
    char buf[160];
    double s = standScore(total, up);
    if (bestMove(total, soft, up) == 'S') {
        snprintf(buf, sizeof buf, "Tip: STAND now (score %+.2f)", s);
        return buf;
    }
    int stopAt = 21;                                   // first hard total the table says stand
    for (int t = 12; t <= 21; t++) if (bestMove(t, false, up) == 'S') { stopAt = t; break; }
    snprintf(buf, sizeof buf, "Tip: HIT -> keep hitting -> STAND at hard %d+ (hit %+.2f vs stand %+.2f)",
             stopAt, hitScore(total, soft, up), s);
    return buf;
}

void printStrategyTable() {
    const char* UP_NAMES[] = {"2", "3", "4", "5", "6", "7", "8", "9", "10", "A"};
    cout << "\nStrategy table (H = hit, S = stand), dealer up card across\n";
    cout << "       ";
    for (auto n : UP_NAMES) cout << setw(3) << n;
    cout << "\n";
    for (int t = 5; t <= 20; t++) {
        cout << "hard " << setw(2) << t;
        for (int up = 2; up <= 11; up++) cout << setw(3) << bestMove(t, false, up);
        cout << "\n";
    }
    for (int t = 13; t <= 20; t++) {
        cout << "A," << t - 11 << "   ";
        for (int up = 2; up <= 11; up++) cout << setw(3) << bestMove(t, true, up);
        cout << "\n";
    }
}
