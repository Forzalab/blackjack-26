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
const string PETAL       = "#9EC5E5";  // flower links
const string PETAL_BACK  = "#e5be9e";  // flower links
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

// y = 0 from bottom, incr up to the top
// dont guard radius, we will adjust by hand, YAGNI
void drawCard(Graph& p0, double x, double y, double w, double h, int rank) {}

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
        drawEdge(g, "Eval", node.name, 0.5, PETAL);
        drawEdge(g, node.name, "Eval", 0.3, PETAL_BACK);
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
            drawNode(g, "bkg"+to_string(x)+" "+to_string(y), 20*x, 20*y, 20, SQUARE, "#000000");
        }
    }
    
    drawCard(g, 0, 175, 180, 252, 4);
    drawFlower(g, 200, 200, 50);
//    drawGlyph(b);

    b.setDataStructure(&g);
    b.setTitle("Blackjack");
    g.forceSmallVisualization(true); // for >3k nodes rendering
    b.visualize();

    cout << endl;
}

