#include "bits/stdc++.h"
#include "draw.h"
#include <termios.h>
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
string chatLine();                         // markov chat, defined near main()
void streamLine(const string& who, const string& line, const string& color, int ms);

// ---------- casino: chips, color, jokes ----------
// 256-color ANSI: "\033[38;5;Nm" sets text color N (0..255)
const string RED    = "\033[38;5;203m";  // soft red
const string GREEN  = "\033[38;5;78m";   // felt green
const string YELLOW = "\033[38;5;220m";  // warm yellow
const string CYAN   = "\033[38;5;117m";  // soft aqua
const string GOLD   = "\033[38;5;214m";  // gold, for money
const string PINK   = "\033[38;5;218m";  // pink, for banter
const string GRAY   = "\033[38;5;245m";  // grey, for borders
const string WHITE  = "\033[38;5;255m";  // bright white
const string BOLD   = "\033[1m";         // bold text
const string DIM    = "\033[2m";         // dim text
const string ITALIC = "\033[3m";         // italic text
const string RESET  = "\033[0m";         // back to normal

// title banner, made once with: figlet -f "ANSI Shadow" WHITEJACK (pre-made, so no figlet needed at runtime)
const string TITLE = R"ART(
██╗    ██╗██╗  ██╗██╗████████╗███████╗     ██╗ █████╗  ██████╗██╗  ██╗
██║    ██║██║  ██║██║╚══██╔══╝██╔════╝     ██║██╔══██╗██╔════╝██║ ██╔╝
██║ █╗ ██║███████║██║   ██║   █████╗       ██║███████║██║     █████╔╝
██║███╗██║██╔══██║██║   ██║   ██╔══╝  ██   ██║██╔══██║██║     ██╔═██╗
╚███╔███╔╝██║  ██║██║   ██║   ███████╗╚█████╔╝██║  ██║╚██████╗██║  ██╗
 ╚══╝╚══╝ ╚═╝  ╚═╝╚═╝   ╚═╝   ╚══════╝ ╚════╝ ╚═╝  ╚═╝ ╚═════╝╚═╝  ╚═╝
)ART";

// title split at col 37 (decisions 02:57): WHITE part + JACK part, joined back per row in showTitle()
const string WHITE_ART = R"ART(██╗    ██╗██╗  ██╗██╗████████╗███████
██║    ██║██║  ██║██║╚══██╔══╝██╔════
██║ █╗ ██║███████║██║   ██║   █████╗ 
██║███╗██║██╔══██║██║   ██║   ██╔══╝ 
╚███╔███╔╝██║  ██║██║   ██║   ███████
 ╚══╝╚══╝ ╚═╝  ╚═╝╚═╝   ╚═╝   ╚══════)ART";
const string JACK_ART = R"ART(╗     ██╗ █████╗  ██████╗██╗  ██╗
╝     ██║██╔══██╗██╔════╝██║ ██╔╝
      ██║███████║██║     █████╔╝ 
 ██   ██║██╔══██║██║     ██╔═██╗ 
╗╚█████╔╝██║  ██║╚██████╗██║  ██╗
╝ ╚════╝ ╚═╝  ╚═╝ ╚═════╝╚═╝  ╚═╝)ART";

// card art, 7 wide x 5 tall. replace "RR" with the rank padded to 2 ("A ", "10"), 'S' with the suit glyph
const vector<string> CARD_FRONT = {
    "┌─────┐",
    "│RR   │",
    "│  S  │",
    "│   RR│",
    "└─────┘",
};
const vector<string> CARD_BACK = {
    "┌─────┐",
    "│░░░░░│",
    "│░░░░░│",
    "│░░░░░│",
    "└─────┘",
};
const vector<string> SUIT_GLYPHS = {"♠", "♥", "♦", "♣"}; // hearts + diamonds = RED

const int START_CHIPS = 100;
const int MIN_BET     = 5;
int bankroll = START_CHIPS;   // player's chips, carried across rounds
int bet      = 0;             // this round's bet, set in startRound()
bool autoMode = false;        // true: the game picks hit/stand using the DP scores


// i wish ncurses were here but alas, too late
struct termios terminalState, terminalStateBackup;

void lockInput() {
    // get current settings
    tcgetattr(STDIN_FILENO, &terminalState);
    // snapshot
    terminalStateBackup = terminalState;
    terminalState.c_lflag &= ~ECHO; // stop showing key ... flag
    tcsetattr(STDIN_FILENO, TCSANOW, &terminalState); // apply
    terminalState = {};
}

void releaseInput() {
    tcflush(STDIN_FILENO, TCIFLUSH); // get rid of unread keys
    tcsetattr(STDIN_FILENO, TCSANOW, &terminalStateBackup); // apply old backup
    terminalStateBackup = {};
}

const map<int,string> BET_JOKES = {
    {10, "Tiny bet: even the chips are checking couch cushions."},
    {25, "Small bet: the deck has requested a snack."},
    {50, "Medium bet: one chip just learned your middle name."},
    {100, "Large bet: the dealer's eyebrows are sweating gravy."},
    {INT_MAX, "Sell-my-house bet: the raccoon council demands paperwork."}
};

const vector<string> HIT_JOKES = {
    "HIT. The deck says it has a surprise and poor judgment.",
    "HIT. Summon another card from the cardboard dimension.",
    "HIT. Your chips are chanting for more rectangles.",
    "HIT. The dealer is three raccoons and they smell fear.",
    "HIT. Ask the deck for wisdom; it will provide nonsense.",
    "HIT. Destiny is knocking, probably with a baseball bat."
};

const vector<string> STAND_JOKES = {
    "STAND. Your hand is full enough to qualify as luggage.",
    "STAND. The deck has feelings, and you have hurt them enough.",
    "STAND. Freeze now before your luck grows extra elbows.",
    "STAND. Even the chips agree, and they are tiny tyrants.",
    "STAND. The raccoon dealer has run out of pockets.",
    "STAND. Your cards are perfect-ish, which is legally enough."
};

const vector<string> WIN_JOKES = {
    "WIN. You beat the dealer and possibly several raccoons.",
    "WIN. Your cards formed a tiny parade and won the trophy.",
    "WIN. The chips are applauding with their flat little hands.",
    "WIN. Victory tastes like cardboard and suspicious gravy.",
    "WIN. The deck admits you were right, but hates admitting it.",
    "WIN. You conquered blackjack; your couch remains unconquered."
};

const vector<string> LOSE_JOKES = {
    "LOSE. Your hand fell apart like a nervous sandwich.",
    "LOSE. The dealer won, and the raccoons are unbearable.",
    "LOSE. Your chips have entered witness protection.",
    "LOSE. The deck says sorry, but it is clearly smirking.",
    "LOSE. Your strategy has been politely eaten by a turnip.",
    "LOSE. Blackjack has defeated you with mathematics and cardboard."
};

const vector<string> PUSH_JOKES = {
    "PUSH. Tie game; your bet returns wearing a tiny mustache.",
    "PUSH. Nobody wins, so the chips are forming a committee.",
    "PUSH. The cards shrugged so hard they became a tie.",
    "PUSH. Your bet returns, confused but financially intact."
};

const vector<string> BROKE_JOKES = {
    "BROKE. No chips left; the raccoons repossessed your optimism.",
    "BROKE. Game over. Your wallet is now a decorative envelope.",
    "BROKE. The chips have fled to start a small government.",
    "BROKE. You are chipless, luckless, and suspiciously rectangular."
};

// in: a joke list -> out: one random line from it
string pickJoke(const vector<string>& jokes) {
    uniform_int_distribution<int> dist(0, (int)jokes.size() - 1);
    return jokes[dist(rng)];
}

// why c++, why so verbose
void sleep(int ms) {
    this_thread::sleep_for(chrono::milliseconds(ms));
}

string colorText(const string& text, const string& color);   // casino fns live above main()
const string BEGIN_LINE = "\r";
const string ERASE_LINE = "\r\033[2K";
const string BACKSPACE = "\b";

void thinkingAnimation(int ms, const string& who, const string& color) {
    cout << endl; // LEAVE A BLANK LINE FOR CURSOR STUFF
    const vector<string> FRAMES = {"⠋","⠙","⠹","⠸","⠼","⠴","⠦","⠧","⠇","⠏"};
    const vector<string> THINKING_SLUGS = {
        "consulting the casino cat...",
        "asking the deck how it feels...",
        "counting cards (badly)...",
        "bribing the RNG with tuna...",
        "shuffling thoughts, not cards...",
        "calculating vibes to 3 decimals...",
        "the house is thinking. the house always wins...",
        "petting the ace of spades...",
        "rolling dice in a card game...",
        "loading 1 GB of meows...",
        "doing a Markov chain on feelings...",
        "betting it all on black (a cat)...",
        "memoizing regret...",
        "praying to the 52 card gods...",
        "licking the chips...",
        "flipping coins...",
        "monte carlo stimulating...",
        "folding laundry. wrong game...",
        "checking if 9 + 10 = 21...",
    };
    int frameDelayMs = 280; // how long between each frame
    int thinkSlugCurrIndex{};
    for (int i = 0; ms >= 0; i++) {
        int frameCurrentIndex = i % FRAMES.size(); // i is frame period
        if (i % 9 == 0) thinkSlugCurrIndex = rand() % THINKING_SLUGS.size(); 
        cout << BEGIN_LINE << FRAMES[frameCurrentIndex] << " " << colorText(who, ITALIC) << " is " << colorText(THINKING_SLUGS[thinkSlugCurrIndex], BOLD); // NEVER NEWLINE THIS
        cout.flush(); // push animation out now
        sleep(frameDelayMs);
        ms -= frameDelayMs;
        cout << ERASE_LINE;
    }
}

int askBet();
void payout(int result);
string hintLine(const Actor& p);
int dealerUpValue();
enum Hand : bool;                               // defined with the DP code below
Hand handType(const Actor& p);
double standScore(int playerTotal, int dealerUpCard);
double hitScore(int playerTotal, Hand playerHand, int dealerUpCard, bool isRoot = true);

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


struct ModelNode {
//    string phrase{}; to opt for 1gb model load
    string nextWord{};
    long long occurence{};
    double ncpCum{};
};

using ModelTable = unordered_multimap<string, ModelNode>;
ModelTable table3{}, table4{};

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
    char c;
    for (;;) {
        std::cout << "Hit or stand? (h/s): ";
        bool cinGood = (bool)(cin >> c);
        if (cin.eof()) return 's';                          // input closed: stand
        cin.clear();                                        // clear buff
        cin.ignore(42069, '\n');                            // "jump" to next newline for reading
        if (cinGood && (c == 'h' || c == 's')) return c;
    }
}

// in: nothing -> out: true for 'y', false for 'n' (asks again if invalid)
bool askYesNo() {
    char c;
    while (1) {
        std::cout << "Draw BRIDGES or play again? [y] [n] [b]ridges ";
        bool cinGood = (bool)(cin >> c);
        if (cin.eof()) return false;                        // input closed: quit
        cin.clear();                                        // clear buff
        cin.ignore(42069, '\n');                            // "jump" to next newline for reading
        if (!cinGood) continue;
        if (c == 'y') return true;
        if (c == 'n') return false;
        if (c == 'b') {
            // much mroe helpful msg this way
            try { drawBridges(); }
            catch (const string& e) { cerr << "BRIDGES: " << e << endl; }
        }
    }
}

// ---------- end of round ----------
// in: nothing -> out: round restarted on 'y', otherwise the game just ends
void playAgain() {
    if (bankroll < MIN_BET) {                                   // broke: game over
        cout << colorText(pickJoke(BROKE_JOKES), RED) << endl;
        return;
    }
    if (askYesNo()) startRound();
}

// in: winner's name and reason -> out: result printed, then playAgain()
void win(const std::string& winner, const std::string& reason) {
    std::cout << "\n*** " << winner << " wins: " << reason << " ***\n";
    payout(winner == actors.front().name ? 1 : -1);            // M1: one player
    playAgain();
}

// in: reason -> out: "push" printed, then playAgain()
void push(const std::string& reason) {
    std::cout << "\n*** Push (tie): " << reason << " ***\n";
    payout(0);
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
    else if (handTotal(d) < DEALER_STAND) {
        lockInput();
        thinkingAnimation(1500, "DEALER", PINK+DIM);
        string line = chatLine();
        streamLine("DEALER", line, PINK, 100);
        releaseInput();
        draw(d, true);    // puppet: forced hit
    }
    else                                d.done = true;      // forced stand
    eval();
}


// only calc what is seen from player side - aka as if player hand calc this probability, WITHOUT peeking at other hidden card
double bustChance(const Actor &a) {
    //    if (actor.isDealer) cant happen, the code line 270 ish guards it already
    set<int> dealt;
    int currentCardTotal = 0;
    // get curr player card
    for (auto card : a.cards) {
        int id = ((int)card.rank << 2) + (int)card.suit;
        dealt.insert(id);
        currentCardTotal += cardValue(card);
    }
    // get DEALER visible card, cuz it wont be given to that player but affects bust chance
    // add naively what is SHOWN, cuz every card is unique (one 52-deck for now)
    for (auto card : dealer().cards) {
        if (!card.faceUp)
            continue;
        int id = ((int)card.rank << 2) + (int)card.suit;
        dealt.insert(id);
    }
    // cross check with UNDRAWN card so far
    // UNDRAWN menas from player POV, so hidden card of delaer and other IS included
    // bcs this thing is from player POV!!! realism
    double totalLiveCount = 0, bustLiveCount = 0;
    for (auto card : ALL_CARDS) {
        int id = ((int)card.rank << 2) + (int)card.suit;
        if (dealt.count(id))
            continue;     // dealt inventory contains ISSUED cards (to dealer and to player), so we only check with all UNDRAWN cards for the bust math
        totalLiveCount++; // only undrawn gets counted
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
    cout << hintLine(p);
    char choice;
    if (autoMode) {
        lockInput();
        thinkingAnimation(3500, "PLAYER", CYAN+DIM);
        string line = chatLine();
        streamLine("PLAYER", line, CYAN, 100);
        releaseInput();
        int dealerCardUp = dealerUpValue();
        double hitGain   = hitScore(handTotal(p), handType(p), dealerCardUp);
        double standGain = standScore(handTotal(p), dealerCardUp);
        bool betterToHit = (hitGain >= standGain);
        choice = betterToHit ? 'h' : 's';
        cout << "Auto picks: " << (betterToHit ? "HIT" : "STAND") << endl;
        sleep(2000); // realism
    } else {
        choice = askHitOrStand();
    }
    if (choice == 'h') {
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
    bet = askBet();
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

// MARKOV CHAIN + BIG-O (Tony)
// dealerEnd state/node is determined by current total and hand. except when dealer hand busts (>21) or stand (17<=x<=21),
// we always move to the next state (ace up, ace down, or none, together with new cards -> total up and hand changes).
// dealerEnd only needs current total+hand to calc its value, so whatever card that elads to its current state doesnt matter (FSM like)
// both dealerEnd and hitScore is O(1) ((21-2+1) * 2 ~= 40 states, * 13 cards = constant) bcs ecah state invokes exactly 13 cards everytime,
// each add one memoized recursive call; without the memo, function has exponential runtime.
double dealerEnd(int currentTotal, Hand currentHand, DealerHand stopAtHand, bool isRoot = true) {
    int lookupId = encode(currentTotal, currentHand);

    // base case using constant - "backtrack" shall run below this if-section instead
    if (isRoot)
        dealerBustMap.clear(); // no async use, so one umap for 2 diff function is fine - they run seq

    bool dealerBusted = currentTotal > 21;
    bool dealerStopped = currentTotal >= 17; // bust will catch >21 case FIRST anw
    bool totalMatchesTarget = currentTotal == stopAtHand;

    bool inModeBust = stopAtHand == DealerHand::bust;
    bool inModeNotBust = stopAtHand != DealerHand::bust;

    bool goalReached = (inModeBust && dealerBusted)              // base case at bust in bust mode
                       || (inModeNotBust && totalMatchesTarget); // base case: total match in non-bust mode

    if (dealerBustMap.count(lookupId))
        return dealerBustMap.at(lookupId); // mem-mœi-së
    else if (dealerStopped)
        return goalReached;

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
        // if gonna bust -> dont continue counting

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

// calc P(win) - P(lose) ~ how much u got from a move OVERALL, aka expected value from repeatedly doing that move
// minus lose, plus win
double standScore(int playerTotal, int dealerUpCard) {
    double pWin = 0.0, pLose = 0.0;

    if (playerTotal > 21)
        return -1;

    // not bust
    for (int dealerTotal = 17; dealerTotal <= 22 /* 22 is all bust cases */; dealerTotal++) {
        // assume all we know about TOTAL is dealer's visible card (treating hidden card as undrawn)
        // then, an ace becomes a soft and the dealerEnd func assumed that Ace to be 11. Other held card is hard bcs we do not have an Ace.
        Hand assumedHand = (dealerUpCard == 1) ? Hand::softHand : Hand::hardHand;
        dealerUpCard = (dealerUpCard == 1) ? 11 : dealerUpCard; // Ace 11 soft for dealerEnd
        // we just grab the chance THAT the dealer meets the expected total from that upcard
        double dealerChance = dealerEnd(dealerUpCard, assumedHand, static_cast<DealerHand>(dealerTotal));
        if (dealerTotal == 22 || playerTotal > dealerTotal)
            pWin += dealerChance;
        else if (playerTotal < dealerTotal)
            pLose += dealerChance; // dealer didnt bust. if dealer bust, this case fail
    }

    return pWin - pLose;
}

// METRICS GLOSSARY
// bustChance: prob bust if player hit (one card)
// standScore: $$$ avg if player stand (P(win) - P(lose))
// hitScore:   $$$ avg if player hit (then keep playing smart)
// standChance = 0 and is meaningless to compute, since you can never stand on a bust (>21). ur fate when standing is effectively decided by dealerEnd().

void printAskedCount() {
    for (int i = 2; i <= 21; i++) { // over 16 or udner 2 is rejected, memoized via fixed retval
        cout << "dealerBust(" << i << ") called " << askedCount[i] << " times" << endl;
    }
}


unordered_map<int, double> playerHitMap{};
double hitScore(int playerTotal, Hand playerHand, int dealerUpCard, bool isRoot) { // isRoot defaults to true (see forward decl)
    if (isRoot) playerHitMap.clear();
    int encoded = encode(playerTotal, playerHand); // omits dealer card encoding bcs it stays constant on a recursive tree traversal.
    if (playerHitMap.count(encoded))
        return playerHitMap.at(encoded);
    else if (playerTotal > 21) return -1;
    else if (playerTotal < 2) return -1;
    double score = 0, totalRun = 0;
    for (int i = 1; i <= 13; i++) {
        int card = i;
        if (card > 10) card = 10;
        int newTotal = playerTotal + card;
        Hand newPlayerHand = playerHand;
        if (playerHand == Hand::softHand && newTotal > 21) {
            newTotal -= ACE_BONUS;
            newPlayerHand = Hand::hardHand;
        }
        else if (playerHand == Hand::hardHand && newTotal <= 21 && card == 1 && newTotal + ACE_BONUS <= 21) {
            newTotal += ACE_BONUS;
            newPlayerHand = Hand::softHand;
        }
        double standScoreNew = standScore(newTotal, dealerUpCard); // after a hit branch, u just stand.
        double hitScoreNew = hitScore(newTotal, newPlayerHand, dealerUpCard, false);
        score += max(standScoreNew, hitScoreNew); // assume greedy max.
        totalRun++;
    }
    playerHitMap.insert(make_pair(encoded, score/totalRun));
    return score/totalRun;
}

// ---------- casino fns (Tony) ----------
// color text thru ansi
string colorText(const string& text, const string& color) {
    return color + text + RESET;
}

// bet prompting
int askBet() {
    int _bet{};
    bool cinGood = false;
    do {
        cout << "How much to bet? (min $" << MIN_BET << ", you have $" << bankroll << " left) ";
        cinGood = (bool)(cin >> _bet);
        if (cin.eof()) exit(0);                       // input closed: quit the game
        if (!cinGood) cout << colorText("Numbers only, champ.", CYAN) << endl;
        else if (_bet > bankroll) { cinGood = false; cout << colorText("We ain't no lender, bet smaller pls.", CYAN) << endl; }
        else if (_bet < MIN_BET)  { cinGood = false; cout << colorText("Come on, bet more. The casino needs your money.", CYAN) << endl; }
        cin.clear(); // clear buff
        cin.ignore(42069, '\n'); // "jump" to next newline for reading
    } while (!cinGood /* todo: fortify all input, kerney loves to test input for some reason */);

    // if i hit 20 -> 30 -> 40, i bet 29, 30 is the activated msg
    for (const auto& e : BET_JOKES) {
        if (_bet < e.first) { cout << colorText(e.second, YELLOW) << endl; break; }
    }
    return _bet; // glob `bet` assigned in startRound()
}

void payout(int result) {
    bankroll += result * bet;
    if (result == 1)       cout << colorText(pickJoke(WIN_JOKES), GREEN) << endl;
    else if (result == -1) cout << colorText(pickJoke(LOSE_JOKES), RED) << endl;
    else                   cout << colorText(pickJoke(PUSH_JOKES), YELLOW) << endl;
    cout << "Bankroll: $" << bankroll << endl;
}

// ONLY valid during playerTurn, cuz then the dealer only have one face up & one face down.
int dealerUpValue() {
    for (const auto& card : dealer().cards) {
        if (card.faceUp) {
            return (cardValue(card) <= 10) ? cardValue(card) : 1;
        }
    }
    return 0; // bogus value!
}

Hand handType(const Actor& p) {
    int aceAmt = 0, cardValSum = 0;
    for (const auto& card : p.cards) {
        if (card.rank == Rank::Ace) aceAmt++;
        cardValSum += cardValue(card); // assuming no eleven Ace for this loop
    }
    return (aceAmt >= 1 && cardValSum < 22 && cardValSum + ACE_BONUS < 22) ? Hand::softHand : Hand::hardHand; // onyl thig deciding hand is the "sum" hititng a 21 ceilig or not
}

// tip hint, based on the hit-stand table
string hintLine(const Actor& p) {
    auto hitScr = hitScore(handTotal(p), handType(p), dealerUpValue());
    auto standScr = standScore(handTotal(p), dealerUpValue());
    if (hitScr >= standScr)
        return colorText("Tip: ", YELLOW) + colorText(pickJoke(HIT_JOKES), GREEN) + "\n";
    return colorText("Tip: ", YELLOW) + colorText(pickJoke(STAND_JOKES), RED) + "\n";
}

// the best llm on campus (money back guarantee)
constexpr int K = 4;
constexpr double CUTOFF_THRES = 0.5; // for the llm

// KISS: two diff models for k=4 + k=3
ModelTable getModelTable(const string& filepath, int k = K) {
    ModelTable map{};
    ifstream file(filepath);
    string s{};
    while (getline(file, s)) {
        stringstream ss(s);
        string phraseKey{}, nextWord{};
        long long count{};
        bool ok = true;
        // assume input is not malformed, KISS
        for (int i = 0; i < k; i++) {
            string temp{};
            ok &= (bool)(ss >> temp); // if fail, trips to false
            if (!ok) break;
            phraseKey += temp;
            if (i != k-1) phraseKey += " ";
        }
        ok &= (bool)(ss >> nextWord);
        ok &= (bool)(ss >> count);
        if (!ok) continue; // malformed input any point skips to nezt line
        ModelNode node = {nextWord, count};
        map.insert({phraseKey, node});
    }
    return map;
}

string pickNext(const ModelTable& table, const string& phraseKey) {
    auto range = table.equal_range(phraseKey);
    vector<ModelNode> nextWordCandidateList{};
    for (auto it = range.first; it != range.second; ++it) {
        const ModelNode& candidate = it->second;
        nextWordCandidateList.push_back(candidate);
    }
    if (!nextWordCandidateList.size()) return "<E>"; // none found means stop

    // sort by cum value
    struct compNextWord {
        bool operator()(const ModelNode& a, const ModelNode& b) const {
            bool aLessThanB;
            // highest occur first / descending sort
            aLessThanB = (a.ncpCum == 0 && b.ncpCum == 0) ? (a.occurence > b.occurence) : (a.ncpCum < b.ncpCum); // comp fliped for set comp, bcs set order (incl the sue of lower_bound) ASSUMES a<b comp
            // nobody cares about ties, random ties add interesting result
            return aLessThanB;
        }
    };

    // sort
    sort(nextWordCandidateList.begin(), nextWordCandidateList.end(), compNextWord{});

    // weighted roll
    int trimmedSize = max(1, (int)(nextWordCandidateList.size() * CUTOFF_THRES)); // floor
    double total = 0;
    for (int i = 0; i < trimmedSize; i++) {
        total += nextWordCandidateList[i].occurence;
    }

    // BST for closest-value search + weighted roll
    set<ModelNode, compNextWord> nextWordByCum{};
    for (int i = 0; i < trimmedSize; i++) {
        nextWordCandidateList[i].ncpCum = (double) nextWordCandidateList[i].occurence / total;
        if (i != 0) nextWordCandidateList[i].ncpCum += nextWordCandidateList[i-1].ncpCum;
        nextWordByCum.insert(nextWordCandidateList[i]);
    }

    // sample roll using BST
    double roll = (rand() % 10001) / 10000.0; // 0.0000 -> 1.0000
    // duimmy obj for key comp
    ModelNode dummy{}; dummy.ncpCum = roll;
    const auto& resultIter = nextWordByCum.lower_bound(dummy);
    string nextWord = "<E>";
    if (resultIter != nextWordByCum.end()) nextWord = resultIter->nextWord;
    
    return nextWord;
}

struct wordSplit { string firstWord{}; string trimmedWords{}; };
wordSplit removeFirstWord(const string& s) {
    wordSplit sSet = { "", s };
    int startFirstWord = s.find_first_not_of(" \t", 0);
    int endFirstWord = s.find_first_of(" \t", startFirstWord); // find the first WS AFTER the non-whitespace token
    sSet.firstWord = s.substr(startFirstWord, endFirstWord - startFirstWord + 1); // register first word
    sSet.trimmedWords.erase(0,  s.find_first_not_of(" \t", endFirstWord)); // erase everything b4 second word
    return sSet;
}

string trimEndToken(const string& s) {
    auto endLoc = s.find("<E>");
    if (endLoc == string::npos) return s;
    string sTrimmed = s;
    sTrimmed.erase(endLoc); //  cut everythign after end
    return sTrimmed;
}

string trimStartTokens(const string& s) {
    stringstream ss(s);
    string token{}, sTrimmed{};
    while (ss >> token) {
        if (token != "<S>") { 
            sTrimmed += token + " "; // side effect: space to join firstword + the next makeLine call
        }
        token = "";
    }
    return sTrimmed;
}

string makeLine(const ModelTable& table4, const ModelTable& table3, string& lastTokens, int wordCount = 0) {
    auto found = lastTokens.find("<E>");
    bool endReached = (found != string::npos);
    bool wordLimitReached = (wordCount >= 14);
    if (endReached || wordLimitReached) return trimStartTokens(trimEndToken(lastTokens));

    wordSplit sSet = removeFirstWord(lastTokens);
    string firstWord = trimStartTokens(sSet.firstWord);
    string nextWord = pickNext(table4, lastTokens);
    string altNextWord = pickNext(table3, sSet.trimmedWords);

    // coin flip for 4 or 3 words variant
    int coinFlip = (rand() % 2);
    if (coinFlip) {
        nextWord = (nextWord.find("<E>") != string::npos) ? altNextWord : nextWord;
    }
    else {
        nextWord = (altNextWord.find("<E>") != string::npos) ? nextWord : altNextWord;
    }
    // rand = 1. 1 has <E> -> next, 1 doesnt have <E> -> alt
    // rand = 0. 0 has <E> -> alt, 0 doesnt have <E> -> next
    
    // shift tokens
    lastTokens = sSet.trimmedWords + nextWord;
    return firstWord + makeLine(table4, table3, lastTokens, wordCount+1);
}


void showTitle(); // defined below Grid2ASCII

// draw stuff w/o ncurses here we go
struct Pixel {
    string color{}, glyph{}; // ONE CHAR ONLY. string is for storing extra info
};

using PixelRow = vector<Pixel>;
using Grid = vector<PixelRow>;

// ref to make it cheep
void overlayFrgOnGrid(Grid& bkg, const Grid& frg, int offsetX = 0, int offsetY = 0) {}

int utf8GlyphLength(char c) {
    // pure ANSI magic, so many magic
    unsigned char uc = (unsigned char)c; // char is signed so comaprision gets wokny
    if (uc < 0x80) return 1;
    else if ((uc & 0xE0) == 0xC0) return 2;
    else if ((uc & 0xF0) == 0xE0) return 3;
    else if ((uc & 0xF8) == 0xF0) return 4;
    else return 1;
}

Grid ASCII2Grid(const string& str) {
    Grid grid{};
    PixelRow pr{};
    Pixel pixel{}; // need reset color as deafult color
    string potentialColorToken{}, finalizedCurrentColor{};
    auto it = str.begin();
    while (1) {
        // final push, wow its a boy.. or girl
        if (it == str.end()) {
            if (!pr.empty()) grid.push_back(pr); // last row had no '\n'
            break;
        }

        potentialColorToken += *it;
        
        char c = *it;
        bool startColorToken = potentialColorToken[0] == '\033'; /* one-char ANSI, not 3; assuming NO escaping string */
        bool endColorToken = c == 'm'; // end of color token, m is for magic
        bool endString = c == '\n'; // end of string is handled by the loop end
        bool canClearToken = (!startColorToken) || (startColorToken && endColorToken);
        int byteLength = utf8GlyphLength(c);
        
        // asusming no stray color token, as in color doesnt abruptly newline or end
        if (startColorToken && endColorToken) {
            if (potentialColorToken != RESET)
                finalizedCurrentColor += potentialColorToken; // append behavior
            else
                finalizedCurrentColor = RESET; // RESET token behavior, extra ANSI magic
        } else if (!startColorToken && !endString) {
            // add PER CHARACTER except colored pxl
            pixel.glyph += string(it, it + byteLength);
            pixel.color = finalizedCurrentColor; // preserves color across newlines
            pr.push_back(pixel);
            pixel = {};
        } else if (!startColorToken && endString) {
            // end of row
            grid.push_back(pr);
            pr = {}, pixel = {}; // wipe
        }

        if (canClearToken)
            potentialColorToken = "";

        it += byteLength; // assumes ANSI color token is one byte
    }
    return grid;
}

// in: grid -> out: printable string, each pixel = its colour + its glyph, RESET at each row end
string Grid2ASCII(const Grid& grid) {
    string out{};
    for (const PixelRow& row : grid) {
        for (const Pixel& pixel : row) {
            out += pixel.color;
            out += pixel.glyph;
        }
        out += RESET + "\n";
    }
    return out;
}

// in: left + right grid -> out: one grid, row i = left row i then right row i. sloppy: assumes same height
Grid joinGrids(const Grid& left, const Grid& right) {
    Grid joined = left;
    for (int i = 0; i < (int)joined.size() && i < (int)right.size(); i++) {
        joined[i].insert(joined[i].end(), right[i].begin(), right[i].end());
    }
    return joined;
}

// in: width -> out: one row of mini suit glyphs, colours alternate white / red
PixelRow suitFrameRow(int width) {
    PixelRow row{};
    for (int i = 0; i < width; i++) {
        Pixel pixel{};
        pixel.glyph = SUIT_GLYPHS[i % SUIT_GLYPHS.size()];
        pixel.color = (i % 2 == 0) ? WHITE : RED;
        row.push_back(pixel);
    }
    return row;
}

// title = suit row / WHITE (white) + JACK (red) / suit row
void showTitle() {
    Grid whitePart = ASCII2Grid(colorText(WHITE_ART, WHITE));
    Grid jackPart  = ASCII2Grid(colorText(JACK_ART, RED));
    Grid title = joinGrids(whitePart, jackPart);

    int width = title.empty() ? 0 : title[0].size();
    title.insert(title.begin(), suitFrameRow(width)); // top frame
    title.push_back(suitFrameRow(width));             // bottom frame

    cout << Grid2ASCII(title);
}

// shorthand
string chatLine() {
    string startTokens = "<S> <S> <S> <S>";
    return makeLine(table4, table3, startTokens);
}

// start line blinker
void blinker(int ms) {
    cout << endl;
    int frameDelayMs = 280; // how long between each frame
    const vector<string> BLINK_FRAMES = {" ","▇"};
    for (int i = 0; ms >= 0; i++) {
        int frameCurrentIndex = i % BLINK_FRAMES.size(); // i is frame period
        cout << BEGIN_LINE << BLINK_FRAMES[frameCurrentIndex]; // NEVER NEWLINE THIS
        cout.flush(); // push animation out now
        sleep(frameDelayMs);
        ms -= frameDelayMs;
        cout << ERASE_LINE;
    }    
}

void streamLine(const string& who, const string& line, const string& color, int ms) {
    blinker(2500);
    cout << colorText(who + ": ", color) << endl;
    stringstream ss(line);
    const string CURSOR = "▇";
    string token{};
    while (ss >> token) { // stops when no words left (ss.str() never empties -> was an infinite loop)
        cout << token << " " << CURSOR; // NEVER NEWLINE THIS
        cout.flush();
        sleep(ms);
        cout << BACKSPACE << " ";
    }
    cout << BACKSPACE << endl;
}

int main() {
    srand(time(NULL));
    showTitle();
    table3 = getModelTable("m3.small.model",3);
    table4 = getModelTable("m4.small.model",4);
    buildTable();
    buildSeats();
    cout << "Auto play? (y/n) ";
    char c; bool status = false;
    do {
        status = (bool)(cin >> c);
        if (cin.eof()) break;                           // input closed: auto stays off
        cin.clear();                                    // clear buff
        cin.ignore(42069, '\n');                        // "jump" to next newline for reading
        if (c == 'y') autoMode = true;
        else if (c == 'n') autoMode = false;
    } while (!status);
    startRound();
    return 0;
}
