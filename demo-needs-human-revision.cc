// very very bare game, will migrate ASAP
// this is for proto only, will be scrapped/changed!!!
// plan is FSM, [Players] <-> [Eval, the center node] <-> [Dealer] going around in a CLList.
// 


#include "bits/stdc++.h" // no meed to improt anything anymore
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
// factory to make face-up card.
// only dealer gets the face down once at build stage
Card makeCard(Rank rank, Suit suit) { return Card{rank, suit, true}; }

// fast way to get dealer obj
Actor& dealer() { return actors.back(); }

// name mapping
std::string cardName(const Card& c) {
    static const char* RANKS[] = {"2","3","4","5","6","7","8","9","10","Jack","Queen","King","Ace"};
    static const char* SUITS[] = {"Spades","Clubs","Hearts","Diamonds"};
    return std::string(RANKS[(int)c.rank]) + " of " + SUITS[(int)c.suit];
}

// get card actual value form enum
int cardValue(const Card& c, bool aceTenTriggered = false) {
    if (c.rank == Rank::Ace && aceTenTriggered) return FACE_VALUE;
    if (c.rank == Rank::Ace) return ACE_LOW; // so... we shoudl split this cond into clear AceTen condition, or a flag. propsoal: see param.
    if (c.rank >= Rank::Ten) return FACE_VALUE;
    return (int)c.rank + FIRST_RANK_VALUE;
}

// best hand for player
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

// does the dealer still has a face-down card?
bool hasHoleCard(const Actor& a) {
    for (const Card& c : a.cards) if (!c.faceUp) return true;
    return false;
}

// is every non-dealer actor done "playing"?
bool allPlayersDone() {
    for (const Actor& a : actors) if (!a.isDealer && !a.done) return false;
    return true;
}

// is everyone (non-dealer) busted?
bool allPlayersBusted() {
    for (const Actor& a : actors) if (!a.isDealer && !a.busted) return false;
    return true;
}

// is the sum of exactly 2 cards total a NATURAL 21?
// the nature of this game makes it so that hand size onyl incr,
// so checking 2 = checking FIRST 2 cards 
bool isNatural(const Actor& a) {
    return a.cards.size() == (size_t)CARDS_PER_HAND && handTotal(a) == BLACKJACK;
}

// ---------- setup ----------
// in: nothing -> out: ALL_CARDS filled with 52 cards (rank outer, suit inner)
// put into a static block and then init a const vector pls this makes me so sad
// will refactor!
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

// wipe data for new round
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
    std::string line;
    for (;;) {
        std::cout << "Play again? (y/n): ";
        if (!std::getline(std::cin, line)) return false;    // input closed: quit
        if (!line.empty() && line[0] == 'y') return true;
        if (!line.empty() && line[0] == 'n') return false;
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
    if (p.done) current = current->next; // if chekc unnecessary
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

int main() {
    buildTable();
    buildSeats();
    startRound();
    return 0;
}

