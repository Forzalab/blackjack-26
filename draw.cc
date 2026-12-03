#include "Bridges.h"
#include "GraphAdjList.h"
#include "bits/stdc++.h"

using namespace bridges;
using namespace std;

// ---- palette boilerplate----
const string SUIT_RED    = "#C8323C";  // pips, digits
const string BORDER      = "#4A4A55";  // card box Nodes
const string BORDER_EDGE = "#9A9AA5";  // links between border Nodes
const string EVAL        = "#D62828";  // flower centre
const string STATE       = "#F07070";  // 9 state nodes
const string PETAL       = "#4682B4";  // flower links
const string PETAL_BACK  = "#D98E3A";  // flower links
const string GLYPH       = "#1D2330";  // JP character
const string ACCENT      = "#E0A800";  // spare: win highlight
const string CHIP_CREAM  = "#F3E6C4";  // chip inserts (later)

using Graph = GraphAdjList<string, string, string>;

// magic table for size conversion
const unordered_map<Shape, double> width_map {
    {CIRCLE,   3.568},
    {SQUARE,   3.162},
    {DIAMOND,  3.398},
    {TRIANGLE, 4.806},
    {CROSS,    4.243},
    {STAR,     5.677},
    {WYE,      4.663},
};

double getSizeFor(const Shape& shape, double desiredWidth) {
    double d1 = width_map.at(shape);
    return (2 * desiredWidth / d1) * (2 * desiredWidth / d1);
}
void drawNode(Graph& g, const string& name, double x, double y, double size, const Shape& shape, const string& color, const string& label = "") {
    // shape always centers at (x,y), not top-left!!!!!!!!!

    // (0,0) top left, x right y down
    // shift 150px bcs BRIDGES js code pins camera default at that point
    double xx = 2*(x - 150);
    double yy = 2*(150 - y);

    // add size by a little bit to induce anti-anti-aliasing
    size += 1;
    
    g.addVertex(name, "");
    auto* vertex = g.getVertex(name);
    vertex->setLocation(xx, yy);
    vertex->setShape(shape);
    vertex->setSize(getSizeFor(shape, size));
    vertex->setColor(color);
    vertex->setLabel(label);
}

void drawEdge(Graph& g, const string& from, const string& to, double thiccness, const string& color) {
    if (from == to) throw runtime_error("2 nodes r the same!!!");
    g.addEdge(from, to);
    auto* edge = g.getLinkVisualizer(from, to);
    edge->setColor(color);
    edge->setThickness(thiccness);
}
// ---- card: every dot is a graph node, pinned. pixels, (0,0) top left, y DOWN (same as drawNode) ----
int cardSerial = 0; // unique node names: c0, c1, c2... (addVertex needs unique keys)

// one card node, auto-named. returns the name so edges can join it
string cardDot(Graph& g, double x, double y, double width, const Shape& shape, const string& color) {
    string name = "c" + to_string(cardSerial++);
    drawNode(g, name, x, y, width, shape, color); // label "" -> no tiny "c17" texts
    return name;
}

using Path = vector<pair<double, double>>; // list of (x, y) points

// straight run A -> B, a point every ~step px. lerp: A + (B - A) * i / n. end point left out (next run starts there)
void line(Path& p, double x1, double y1, double x2, double y2, double step) {
    int n = round(hypot(x2 - x1, y2 - y1) / step);
    for (int i = 0; i < n; i++)
        p.push_back({x1 + (x2 - x1) * i / n, y1 + (y2 - y1) * i / n});
}

// quarter circle around (cx,cy), angle deg0 -> deg0+90. point on circle = centre + r*(cos a, sin a)
void arc(Path& p, double cx, double cy, double r, double deg0, double step) {
    int n = max(2, (int)round(M_PI / 2 * r / step)); // quarter circumference / spacing
    for (int i = 0; i < n; i++) {
        double a = (deg0 + 90.0 * i / n) * M_PI / 180;
        p.push_back({cx + r * cos(a), cy + r * sin(a)});
    }
}

// rounded rectangle = 4 sides (shortened by r) + 4 quarter circles, walked clockwise, then a cycle of edges
void drawOutline(Graph& g, double x, double y, double w, double h, double r) {
    Path p;
    double step = 8;
    line(p, x + r, y, x + w - r, y, step);         arc(p, x + w - r, y + r, r, -90, step);    // top, top-right
    line(p, x + w, y + r, x + w, y + h - r, step); arc(p, x + w - r, y + h - r, r, 0, step);  // right, bottom-right
    line(p, x + w - r, y + h, x + r, y + h, step); arc(p, x + r, y + h - r, r, 90, step);     // bottom, bottom-left
    line(p, x, y + h - r, x, y + r, step);         arc(p, x + r, y + r, r, 180, step);        // left, top-left
    vector<string> names;
    for (auto& pt : p) names.push_back(cardDot(g, pt.first, pt.second, 2, CIRCLE, BORDER));
    for (int i = 0; i < (int)names.size(); i++) // % wraps last -> first = closed cycle
        drawEdge(g, names[i], names[(i + 1) % names.size()], 0.5, BORDER_EDGE);
}

// corner number as a 5x7 dot matrix, a node per '1'. flip = -1 walks left + up = rotated 180 deg
void drawDigit(Graph& g, double x, double y, int flip) {
    const vector<string> four = {"00010", "00110", "01010", "10010", "11111", "00010", "00010"};
    double pitch = 3.5;
    for (int row = 0; row < 7; row++)
        for (int col = 0; col < 5; col++)
            if (four[row][col] == '1')
                cardDot(g, x + flip * col * pitch, y + flip * row * pitch, 2.5, CIRCLE, SUIT_RED);
}

// 4 of diamonds. pips = 2 columns x 2 rows mirrored around the card centre. YAGNI: only rank 4 drawn
void drawCard(Graph& g, double x, double y, double w, double h, int rank) {
    drawOutline(g, x, y, w, h, 15);
    double cx = x + w / 2, cy = y + h / 2;
    double dx = 0.22 * w, dy = 0.27 * h;               // pip offsets from centre, real-card layout
    for (int sx : {-1, 1})
        for (int sy : {-1, 1})
            cardDot(g, cx + sx * dx, cy + sy * dy, 22, DIAMOND, SUIT_RED); // 22: size cap is 200, 22+1 -> ~183
    drawDigit(g, x + 10, y + 12, 1);                   // top-left index
    drawDigit(g, x + w - 10, y + h - 12, -1);          // bottom-right, upside down
    cardDot(g, x + 14, y + 44, 8, DIAMOND, SUIT_RED);          // small suit mark under each index
    cardDot(g, x + w - 14, y + h - 44, 8, DIAMOND, SUIT_RED);
}

void drawFlower(Graph& g, double x, double y, double scale = 1) {
    struct classNode {
         double dx;
         double dy;
         double DSize;         
         string name; // label == name
         string color = STATE;
         Shape shape = CIRCLE;
    };
    // precomputed value for flower petals
    const vector<classNode> flowerNodeList {
        {150, 190, 24, "Eval", EVAL, WYE}, // must be first as hub
        {150,   0, 16, "Deal"},
        {246,  44, 16, "CheckNaturals"},
        {298, 157, 16, "PlayerTurn"},
        {280, 285, 16, "DealerTurn"},
        {201, 369, 16, "FlipHole"},
        { 99, 369, 16, "Settle"},
        { 20, 285, 16, "Win"},
        {  2, 157, 16, "Push"},
        { 54,  44, 16, "PlayAgain"},
    };
    // node & edge draw
    for (auto& node : flowerNodeList) {
        drawNode(g, node.name, x + node.dx*scale, y + node.dy*scale, node.DSize, node.shape, node.color, node.name);
        if (node.name == "Eval") continue; // eval always go first
        drawEdge(g, "Eval", node.name, 1, PETAL);
        drawEdge(g, node.name, "Eval", 1, PETAL_BACK);
    }
}

void drawGlyph(Graph& g) {}

void drawBridges() {
    Bridges b(rand()%30 + 696969, "Knelt3801", "1528650419935"); // old code is overriden, dont relitigate about apibkey presence pls
    Graph g;  

    // make bkg
    for (int y = 0; y < 35; y++) {
        for (int x = 0; x < 50; x++) {
            // to avoid grid, we anti alias by setting width > distance --> oevrlap nodes
            // param: coords firts, size later -> size > direction
//            drawNode(g, "bkg"+to_string(x)+" "+to_string(y), 18*x, 18*y, 19, SQUARE, "#F4F1EA");
        }
    }
    
    drawCard(g, 0, 175, 180, 252, 4);
    drawFlower(g, 200, 200);
//    drawGlyph(b);

    b.setDataStructure(&g);
    b.setTitle("Blackjack");
    g.forceSmallVisualization(true); // for >3k nodes rendering
    b.visualize();

    cout << endl;
}

