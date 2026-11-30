#include "bits/stdc++.h"
#include "draw.h"
using namespace std; // for teamates ease of use!!!!!!

const int BLACKJACK        = 21;
const int DEALER_STAND     = 17;
const int MAX_REROLLS      = 10;
const int DECK_SIZE        = 52;
const int ACE_BONUS        = 10;   // ace 1 or 10
const int ACE_LOW          = 1;
const int FACE_VALUE       = 10;   // Ten, Jack, Queen, King
const int FIRST_RANK_VALUE = 2;    // index shift for Rank::Two
const int CARDS_PER_HAND   = 2;
const int SECOND_CARD      = 2;    // 
const int RANK_COUNT = 13;
const int SUITES_COUNT = 4;

enum class Rank { Two = 0, Three, Four, Five, Six, Seven, Eight, Nine, Ten, Jack, Queen, King, Ace };
enum class Suit { Spades = 0, Clubs, Hearts, Diamonds };

struct Card {
    Rank rank;
    Suit suit;
    bool faceUp;
    // rank then suit comp, for ... ??????
    bool operator<(const Card& o) const {
        if (rank != o.rank) return rank < o.rank;
        return suit < o.suit;
    }
};

struct Actor {
    std::string name{};
    bool isDealer;
    std::set<Card> cards;
    bool done;                // stood OR busted
    bool busted;
    std::set<Card> debt;      // dealer inv inly
};

struct Seat {                 // node of CLL
    int actorIndex;
    std::shared_ptr<Seat> next;
};

std::vector<Card> ALL_CARDS;  // todo, prefill then set as const
std::vector<Actor> actors;                // players first, dealer last - use push_back for enforcing this
std::shared_ptr<Seat> firstSeat;
std::shared_ptr<Seat> current;            // whose turn it is
bool justDealt = false;                   // true until eval() does the natural check
std::mt19937 rng{std::random_device{}()};

void eval();                              // forward declarations (tail calls)
void startRound();

// ---------- tiny helpers ----------
// in: rank and suit -> out: a face-up Card
Card makeCard(Rank rank, Suit suit) { return Card{rank, suit, true}; }

// in: nothing -> out: the dealer (always the last actor)
Actor& dealer() { return actors.back(); }

// in: a card -> out: its name as text, e.g. "Ace of Spades"
std::string cardName(const Card& c) {
    static const char* RANKS[] = {"2","3","4","5","6","7","8","9","10","Jack","Queen","King","Ace"};
    static const char* SUITS[] = {"Spades","Clubs","Hearts","Diamonds"};
    return std::string(RANKS[(int)c.rank]) + " of " + SUITS[(int)c.suit];
}

// in: a card -> out: its base value (Ace = 1, faces = 10)
int cardValue(const Card& c, bool aceTenTriggered = false) {
    if (c.rank == Rank::Ace && aceTenTriggered) return FACE_VALUE;
    if (c.rank == Rank::Ace) return ACE_LOW; // so... we shoudl split this cond into clear AceTen condition, or a flag. propsoal: see param.
    // aceTen assignmeny is trust me bro assignment, eval caries the judgrment.
    if (c.rank >= Rank::Ten) return FACE_VALUE;
    return (int)c.rank + FIRST_RANK_VALUE;
}

// in: an actor -> out: best hand total (one Ace may count as 11)
int handTotal(const Actor& a) {
    int sum = 0;
    bool hasAce = false;
    for (const Card& c : a.cards) {
        sum += cardValue(c);
        if (c.rank == Rank::Ace) hasAce = true;
    }
    if (hasAce && sum + ACE_BONUS <= BLACKJACK) sum += ACE_BONUS;
    return sum;
}

// in: an actor -> out: true if the dealer still has a face-down card
bool hasHoleCard(const Actor& a) {
    for (const Card& c : a.cards) if (!c.faceUp) return true;
    return false;
}

// in: nothing -> out: true if every non-dealer actor is done
bool allPlayersDone() {
    for (const Actor& a : actors) if (!a.isDealer && !a.done) return false;
    return true;
}

// in: nothing -> out: true if every non-dealer actor busted
bool allPlayersBusted() {
    for (const Actor& a : actors) if (!a.isDealer && !a.busted) return false;
    return true;
}

// in: an actor -> out: true if exactly 2 cards total 21 (a natural)
bool isNatural(const Actor& a) {
    return a.cards.size() == (size_t)CARDS_PER_HAND && handTotal(a) == BLACKJACK;
}

// ---------- setup ----------
// in: nothing -> out: ALL_CARDS filled with 52 cards (rank outer, suit inner)
// put into a static block and then init a const vector pls this makes me so sad
void buildTable() {
    for (int r = 0; r <= (int)Rank::Ace; r++)
        for (int s = 0; s <= (int)Suit::Diamonds; s++) {
            ALL_CARDS.push_back(makeCard((Rank)r, (Suit)s));
            // int id = (r << 2) + s; // todo: PLS STORE ENUM AS INT AMD USE BITMASK AS ID FOR FASTER ACESS
        }
}

// in: nothing -> out: actors and a circular seat list (player, then dealer last)
void buildSeats() {
    actors.push_back(Actor{"Player", false, {}, false, false, {}}); // player, not a dealer, PLAYER inv, not not stood AND not busted, not busted, DELAER inv
    // HOLY SHIT THE STRUCT ORDERING, IMPOSSIBLE TO RRAD. group by semantic order + verbose field decl pls
    // CHANGE done and busted into "stand" + "busted" ENUMS!!!!! fuck.
    actors.push_back(Actor{"Dealer", true,  {}, false, false, {}});
    std::shared_ptr<Seat> prev;
    // forbnow, onyl two players, so player then dealer is pushed in.
    // future code must KEEP invariants: dealer last.
    for (int i = 0; i < (int)actors.size(); i++) {
        auto seat = std::make_shared<Seat>();
        seat->actorIndex = i;
        if (!firstSeat) firstSeat = seat; else prev->next = seat;
        prev = seat;
    }
    prev->next = firstSeat;               // close the circle
	if (dealer().isDealer != true) throw std::runtime_error("last is not dealer");

}

// in: nothing -> out: every hand, debt set and flag wiped; pointer back at first seat
void newRound() {
    for (Actor& a : actors) {
        a.cards.clear();
        a.debt.clear();
        a.done = false;
        a.busted = false;
    }
    current = firstSeat;
    justDealt = true;
}

// ---------- the "ATM": drawing cards ----------
// in: nothing -> out: index of a card not in the debt set
int pickLiveIndex() {
    std::uniform_int_distribution<int> dist(0, DECK_SIZE - 1);
    int index = dist(rng);
    for (int tries = 0; tries < MAX_REROLLS; tries++) {
        if (dealer().debt.count(ALL_CARDS[index]) == 0) return index;   // live
        index = dist(rng);                                              // dead: reroll
    }
    while (dealer().debt.count(ALL_CARDS[index]) != 0)                  // too many rerolls:
        index = (index + 1) % DECK_SIZE;                                // walk forward, wrap
    return index;
}

// in: target actor and faceUp flag -> out: one live card added to target and to the debt
void draw(Actor& target, bool faceUp) {
    Card c = ALL_CARDS[pickLiveIndex()];
    c.faceUp = faceUp;
    dealer().debt.insert(c);
    target.cards.insert(c);
}

// in: nothing -> out: every actor holds 2 cards; dealer's 2nd is face down
void deal() {
    for (Actor& a : actors)
        for (int n = 1; n <= CARDS_PER_HAND; n++)
            draw(a, !(a.isDealer && n == SECOND_CARD));
}

// ---------- display ----------
// in: an actor -> out: its hand printed (hole card hidden)
void showHand(const Actor& a) {
    std::cout << a.name << ":";
    for (const Card& c : a.cards)
        std::cout << " [" << (c.faceUp ? cardName(c) : std::string("hidden")) << "]";
    if (!hasHoleCard(a)) std::cout << "  (total " << handTotal(a) << ")";
    std::cout << "\n";
}

// in: nothing -> out: all hands printed
void showTable() {
    std::cout << "\n";
    for (const Actor& a : actors) showHand(a);
}
// ---------- input ----------
// in: nothing -> out: 'h' or 's' typed by the player (asks again if invalid)
char askHitOrStand() {
    std::string line;
    for (;;) {
        std::cout << "Hit or stand? (h/s): ";
        if (!std::getline(std::cin, line)) return 's';      // input closed: stand
        if (!line.empty() && (line[0] == 'h' || line[0] == 's')) return line[0];
    }
}

// in: nothing -> out: true for 'y', false for 'n' (asks again if invalid)
bool askYesNo() {
    string line;
    while (1) {
        std::cout << "Draw BRIDGES or play again? [y] [n] [b]ridges ";
        if (!std::getline(std::cin, line)) return false;    // input closed: quit
        if (!line.empty() && line[0] == 'y') return true;
        if (!line.empty() && line[0] == 'n') return false;
        if (!line.empty() && line[0] == 'b') {
            // much mroe helpful msg this way
            try { drawBridges(); }
            catch (const string& e) { cerr << "BRIDGES: " << e << endl; }
        }
    }
}

// ---------- end of round ----------
// in: nothing -> out: round restarted on 'y', otherwise the game just ends
void playAgain() {
    if (askYesNo()) startRound();
}

// in: winner's name and reason -> out: result printed, then playAgain()
void win(const std::string& winner, const std::string& reason) {
    std::cout << "\n*** " << winner << " wins: " << reason << " ***\n";
    playAgain();
}

// in: reason -> out: "push" printed, then playAgain()
void push(const std::string& reason) {
    std::cout << "\n*** Push (tie): " << reason << " ***\n";
    playAgain();
}

// in: the natural winner -> out: nothing (hook for future expansion)
void onNatural(Actor&) {}

// ---------- FSM states ----------
// in: nothing -> out: hole card turned face up (erase + modify copy + reinsert)
void flipHole() {
    Actor& d = dealer();
    for (auto it = d.cards.begin(); it != d.cards.end(); ++it) {
        if (!it->faceUp) {
            Card flipped = *it;
            d.cards.erase(it);
            flipped.faceUp = true;
            d.cards.insert(flipped);
            return;
        }
    }
}

// in: nothing -> out: round decided by comparing hands, then win() or push()
void settle() {
    flipHole();
    showTable();
    Actor& p = actors.front();            // M1: one player
    Actor& d = dealer();
    if (p.busted)      return win(d.name, "player busted");
    if (d.busted)      return win(p.name, "dealer busted");
    if (handTotal(p) > handTotal(d)) return win(p.name, "higher total");
    if (handTotal(d) > handTotal(p)) return win(d.name, "higher total");
    push("equal totals");
}

// in: nothing -> out: dealer hits below DEALER_STAND else stands; then eval()
void dealerTurn() {
    Actor& d = dealer();
    if (allPlayersBusted())             d.done = true;      // no need to draw
    else if (handTotal(d) < DEALER_STAND) draw(d, true);    // puppet: forced hit
    else                                d.done = true;      // forced stand
    eval();
}


double bustChance(const Actor& a) {
//    if (actor.isDealer) cant happen, the code line 270 ish guards it already
    set<int> dealt;
    int currentCardTotal = 0;
    for (auto card : a.cards) {
        int id = ((int)card.rank << 2) + (int)card.suit;
        dealt.insert(id);
        currentCardTotal += cardValue(card);
    }
    double totalLiveCount=0, bustLiveCount=0;
    for (auto card : ALL_CARDS) {
        int id = ((int)card.rank << 2) + (int)card.suit;
        if (dealt.count(id)) continue;
        totalLiveCount++;
        int nextLiveCard = cardValue(card);
        int nextTotal = currentCardTotal + nextLiveCard;
        bustLiveCount += (double)(nextTotal > 21);
    }
	return bustLiveCount / totalLiveCount;
}

// in: nothing -> out: player hit or stood; pointer advanced if done; then eval()
void playerTurn() {
    Actor& p = actors[current->actorIndex];
    showTable();
    cout << "bust chance is " << bustChance(p) * 100 << "%" << endl;
    if (askHitOrStand() == 'h') {
        draw(p, true);
        if (handTotal(p) > BLACKJACK) { p.busted = true; p.done = true; }
    } else {
        p.done = true;
    }
    if (p.done) current = current->next;
    eval();
}

// in: nothing -> out: round decided if a natural exists, otherwise nothing
bool checkNaturals() {
    Actor& d = dealer();
    bool dealerNat = isNatural(d);
    for (Actor& p : actors) {
        if (p.isDealer || !isNatural(p)) continue;
        flipHole();
        showTable();
        onNatural(p);
        if (dealerNat) push("both have a natural 21");
        else           win(p.name, "natural 21");
        return true;
    }
    if (dealerNat) {
        flipHole();
        showTable();
        onNatural(d);
        win(d.name, "natural 21");
        return true;
    }
    return false;
}

// in: nothing -> out: marks busted actors done
void markBusted() {
    for (Actor& a : actors)
        if (handTotal(a) > BLACKJACK) { a.busted = true; a.done = true; }
}

// HUB: in: nothing -> out: sends control to the right state (safe to run repeatedly)
void eval() {
    if (justDealt) {                                  // (1) natural check, once per round
        justDealt = false;
        if (checkNaturals()) return;
    }
    markBusted();                                     // (2)
    Actor& seatActor = actors[current->actorIndex];
    if (!seatActor.isDealer && !seatActor.done)       // (3)
        return playerTurn();
    if (allPlayersDone() && !dealer().done) {         // (4)
        if (hasHoleCard(dealer())) flipHole();
        return dealerTurn();
    }
    if (dealer().done) return settle();               // (5)
}

// in: nothing -> out: a fresh round dealt and the FSM started
void startRound() {
    newRound();
    deal();
    eval();
}

vector<long long> askedCount(64, 0); // max val encoding 6 bits

unordered_map<int, double> dealerBustMap{}; // 6 bit total-softHand -> bust chance

enum Hand : bool { softHand = 0,
                   hardHand = 1 };
enum DealerHand : int { card17 = 17,
                        card18,
                        card19,
                        card20,
                        card21,
                        bust };
// utility func feels lamdba-y
auto encode = [](int i, Hand h) -> int {
    return (i << 1) + (int)h;
};
auto decode = [](int encoded, bool pairLoc) -> int {
    return (pairLoc) ? (encoded % 2) : (encoded >> 1); // loc 1, loc 0
};

double dealerBust(int currentTotal, Hand currentHand, bool isRoot = true) {
    int lookupId = encode(currentTotal, currentHand);

    // base case using cosntant - "backtrack" shall run below this if-section instead
    if (isRoot)
        dealerBustMap.clear();

    if (currentTotal > 21)
        return 1; // == 21 is checkable and not bust, bcs we need it for recursive call. actual gameplay will handle 21. dealer must bust over 21
    else if (currentTotal < 2)
        return -1;
    else if (currentTotal >= 17 && currentTotal <= 21)
        return 0; // dealer must stand over 16. w/o this dealer bust even if he plays till heat death of the universe
    else if (dealerBustMap.count(lookupId))
        return dealerBustMap.at(lookupId); // mem-mœi-së

    askedCount[lookupId]++; // for recursive call count. assume root call is uncounted

    // otherwise, dealer must hit.
    double totalRun = 0, bustRun = 0;
    vector<int> canHit{};

    for (int i = 1; i <= 13; (i++ && totalRun++)) { // 11..13 is J Q K
        int cardValue = (i > 10) ? 10 : i;          // J Q K.  will reuse cardValue later
        bool willBust = (cardValue + currentTotal > 21);
        bool isAce = (i == 1);
        bool isHardHand = (currentHand == Hand::hardHand);
        bool isSoftHand = (currentHand == Hand::softHand);
        bool elevenWillBust = (cardValue + currentTotal + ACE_BONUS > 21);
        bool canSqueezeAnElevenIn = !willBust && isAce && isHardHand && !elevenWillBust;
        bool aceElevenShouldRetractNow = willBust && isSoftHand;
        bool bustForReal = willBust && isHardHand;

        // ONLY ONE TOTAL FOR ACE IS TRACKED
        // 3-state FSM: under 21 can promote soft, over 21 demote

        if (aceElevenShouldRetractNow)
            canHit.push_back(encode(cardValue + (currentTotal - ACE_BONUS), Hand::hardHand)); // ace used up for the 11, so it ensures the one used here is the only one provided prev "currentTotal" correctly keeps track of Ace. never soft false becoming true, as we do not know dealer inv here
        else if (bustForReal)
            bustRun += 1;
        else if (canSqueezeAnElevenIn)
            canHit.push_back(encode((cardValue + ACE_BONUS) + currentTotal, Hand::softHand));
        else
            canHit.push_back(encode(cardValue + currentTotal, currentHand)); // non-bust card gets a "exploding die reroll"
    }

    // keep totalRun from now on, DO NOT DOUBLE-SUM. any seemingly successful run, we check AGAIN. ex: bustRun of value 4 is 0, but after fiddling, it turns out to be 0.65... then just plus that in the probability calc.

    // do not do magic brnahcing logic in the loop below
    for (auto &encodedTotal : canHit) {
        int nextTotal = decode(encodedTotal, 0);
        Hand nextHand = static_cast<Hand>(decode(encodedTotal, 1));
        double dealerFinalWithNextTotal = dealerBust(nextTotal, nextHand, false);
        if (dealerFinalWithNextTotal < 0)
            continue; // assume good-mannered for now
        bustRun += dealerFinalWithNextTotal;
    }
    double bustChance = bustRun / totalRun;
    dealerBustMap.insert(make_pair(lookupId, bustChance));
    return bustChance;
}

// never run bust case, so naive if-checks is OK
double dealerNonBust(int currentTotal, Hand currentHand, DealerHand stopAtHand, bool isRoot = true) {
    int lookupId = encode(currentTotal, currentHand);

    if (isRoot)
        dealerBustMap.clear(); // no async use, so one umap for 2 diff function is fine - they run seq

    if (currentTotal != stopAtHand && currentTotal >= 17) // hand rule
        return 0;
    else if (currentTotal < 2)
        return -1;
    else if (currentTotal == stopAtHand)
        return 1;
    else if (dealerBustMap.count(lookupId))
        return dealerBustMap.at(lookupId); // mem-mœi-së
    // else: the dealer still hit, cont below

    askedCount[lookupId]++;

    double totalRun = 0, matchRun = 0;
    vector<int> canHit{};

    for (int i = 1; i <= 13; (i++ && totalRun++)) { // 11..13 is J Q K
        // bust here is defiend as going PAST target
        int cardValue = (i > 10) ? 10 : i; // J Q K.  will reuse cardValue later
        bool willBust = (cardValue + currentTotal > 21);
        bool isAce = (i == 1);
        bool isHardHand = (currentHand == Hand::hardHand);
        bool isSoftHand = (currentHand == Hand::softHand);
        bool elevenWillBust = (cardValue + currentTotal + ACE_BONUS > 21);
        bool canSqueezeAnElevenIn = !willBust && isAce && isHardHand && !elevenWillBust;
        bool aceElevenShouldRetractNow = willBust && isSoftHand;
        bool bustForReal = willBust && isHardHand;

        if (aceElevenShouldRetractNow)
            canHit.push_back(encode(cardValue + (currentTotal - ACE_BONUS), Hand::hardHand)); // ace used up for the 11, so it ensures the one used here is the only one provided prev "currentTotal" correctly keeps track of Ace. never soft false becoming true, as we do not know dealer inv here
        else if (canSqueezeAnElevenIn)
            canHit.push_back(encode((cardValue + ACE_BONUS) + currentTotal, Hand::softHand));
        else if (!bustForReal)
            canHit.push_back(encode(cardValue + currentTotal, currentHand)); // non-bust card gets a "exploding die reroll"

        // if gonna bust -> dont count
    }

    for (auto &encodedTotal : canHit) {
        int nextTotal = decode(encodedTotal, 0);
        Hand nextHand = static_cast<Hand>(decode(encodedTotal, 1));
        double dealerFinalWithNextTotal = dealerNonBust(nextTotal, nextHand, stopAtHand, false);
        if (dealerFinalWithNextTotal < 0)
            continue;
        matchRun += dealerFinalWithNextTotal;
    }

    double bustChance = matchRun / totalRun;
    dealerBustMap.insert(make_pair(lookupId, bustChance));
    return bustChance;
}

double dealerEndChance(int currentTotal, Hand currentHand, DealerHand stopAtHand) {
    if (stopAtHand == DealerHand::bust)
        return dealerBust(currentTotal, currentHand);
    else if (stopAtHand != DealerHand::bust)
        return dealerNonBust(currentTotal, currentHand, stopAtHand);
    else
        return -1; // compiler shush
}

double dealerEnd(int currentTotal, Hand currentHand, DealerHand stopAtHand, bool isRoot = true) {
    int lookupId = encode(currentTotal, currentHand);

    // base case using constant - "backtrack" shall run below this if-section instead
    if (isRoot)
        dealerBustMap.clear(); // no async use, so one umap for 2 diff function is fine - they run seq

    bool dealerBusted = currentTotal > 21;
    bool dealerStood = currentTotal >= 17 && currentTotal <= 21;
    bool totalMatchesTarget = currentTotal == stopAtHand;
    bool totalDoesntMatchTarget = currentTotal != stopAtHand;

    bool inModeBust = stopAtHand == DealerHand::bust;
    bool inModeNotBust = stopAtHand != DealerHand::bust;

    bool canTerminateTruthy = (dealerBusted && inModeBust)                             // base case at bust in bust mode
                              || (dealerStood && inModeNotBust && totalMatchesTarget); // base case: total match in non-bust mode
    bool canTerminate = (dealerBusted && inModeBust) || dealerStood;

    if (dealerBustMap.count(lookupId))
        return dealerBustMap.at(lookupId); // mem-mœi-së
    else if (canTerminate)
        return canTerminateTruthy;

    // otherwise, dealer must hit
    double totalRun = 0, matchRun = 0;
    vector<int> canHit{};

    for (int i = 1; i <= 13; i++) { // 11..13 is J Q K
        int cardValue = (i > 10) ? 10 : i;
        bool willBust = (cardValue + currentTotal > 21);
        bool elevenWillBust = (cardValue + currentTotal + ACE_BONUS > 21);
        bool isAce = (i == 1);
        bool isHardHand = (currentHand == Hand::hardHand);
        bool isSoftHand = (currentHand == Hand::softHand);
        bool canSqueezeAnElevenIn = !willBust && isAce && isHardHand && !elevenWillBust;
        bool aceElevenShouldRetractNow = willBust && isSoftHand;

        if (aceElevenShouldRetractNow)
            canHit.push_back(encode(cardValue + (currentTotal - ACE_BONUS), Hand::hardHand));
        else if (canSqueezeAnElevenIn)
            canHit.push_back(encode((cardValue + ACE_BONUS) + currentTotal, Hand::softHand));
        else
            canHit.push_back(encode(cardValue + currentTotal, currentHand)); // non-bust card gets a "exploding die reroll"
        // if gonna bust, still count, but terminate at leaf

        totalRun += 1;
    }

    for (auto &encodedTotal : canHit) {
        int nextTotal = decode(encodedTotal, 0);
        Hand nextHand = static_cast<Hand>(decode(encodedTotal, 1));
        matchRun += dealerEnd(nextTotal, nextHand, stopAtHand, false);
    }

    double matchChance = matchRun / totalRun;
    dealerBustMap.insert(make_pair(lookupId, matchChance));
    return matchChance;
}

void printAskedCount() {
    for (int i = 2; i <= 21; i++) { // over 16 or udner 2 is rejected, memoized via fixed retval
        cout << "dealerBust(" << i << ") called " << askedCount[i] << " times" << endl;
    }
}

int main() {
    srand(time(NULL));
    buildTable();
    buildSeats();
    startRound();
    return 0;
}
