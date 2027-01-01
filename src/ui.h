// What our pages are written with: lines, notes, fields and lists. On the loader's paper, or in the look of the site that is open.
#pragma once
#include "company/company.h"
#include "paper.h"
#include <string>
#include <vector>

namespace ui {
struct Look {
    ImU32 page = 0, panel = paper::Col(paper::kInk, .06f), ink = paper::kInk, muted = paper::kMuted, accent = paper::kInk, on_accent = paper::kPaper, head = paper::kInk, on_head = paper::kPaper, bad = paper::kRed;
    float round = 0; bool paper = true; enum { PLAIN, HEAVY, TYPED } font = PLAIN;
};
extern Look look;
struct Wear { explicit Wear(const Look& l); ~Wear(); Look was; }; // a page in the look of its site
ImU32 Tint(ImU32 c);                                              // the paper's ink, grey and red as this site has them
ImFont* Head();
void Sub(const std::string& t);
void Dim(const std::string& t, ImU32 c = paper::kMuted);
void Rule();
int Choice(const std::vector<std::string>& names, int now, int id);                       // which was clicked, or -1
bool Slide(const char* id, const std::string& label, float* v, const std::string& value);  // 0 to 1
struct Card { explicit Card(const char* id, float w = 0); ~Card(); };                      // a panel as high as what is in it
bool Ware(const char* id, const std::string& item, int shape, const std::string& title, const std::string& small, const std::string& right, const std::string& under, bool open);    // a line of a shop. the item's picture, or by its shape a drawing: 0 vehicle, 1 trailer, 2 attachment, 3 piece
constexpr int FIELD = 8;                                           // a piece of land
constexpr int HEAP = 4;                                            // from here on the shapes are heaps: sand, gravel, clay, dirt
bool Mail(const char* id, const std::string& from, const std::string& subject, const std::string& small, const std::string& when, bool fresh);      // a line of an inbox. fresh: not read yet
void Letter(const std::string& from, const std::string& address, const std::string& to, const std::string& subject, const std::string& when);      // the top of a mail that is open
void Photo(const std::string& item, float high);                   // its picture, large. Nothing where there is none
void Tag(const std::string& t);                                   // a small filled label
struct Style { Style(); ~Style(); ImGuiStyle was; };               // the paper style, where the loader has not put it on
void Text(ImFont* f, float size, const std::string& t, ImU32 c = paper::kInk);
void Row(const std::string& left, const std::string& right, ImU32 c = paper::kInk);      // left, dots, right
bool Pick(const char* id, const std::string& left, const std::string& right, bool open, ImU32 c = paper::kInk);      // such a line that opens
bool Check(const char* id, const std::string& left, const std::string& right, bool on, bool can = true);      // such a line with a box to tick. True: it was clicked
std::vector<std::string> Lines(const std::string& t, float w);      // cut to that width by words, in the font that is on
void Note(const std::string& t, ImU32 c = paper::kMuted);          // wrapped by words
void Keep(char* text, size_t n);                                    // after a text field: a window of another mod that opens at a letter one types does not get the keyboard
bool Field(const char* id, char* text, size_t n, const char* hint);
bool Button(const std::string& t, bool strong = false);
bool Sure(const std::string& id, const std::string& t, const std::string& really);       // needs a second click. True on that
void Unsure();
void Gap(float h = 6);
std::string Trim(const char* t);
bool Has(const std::string& text, const char* part);               // whatever the case; an empty part is in everything
std::string Hours(double h); std::string Count(double n);
std::string Plain(const economy::Goal& g);                         // "Curb"
std::string Named(const economy::Goal& g);                         // "Curb:", before a number
std::string Asked(const economy::Goal& g);                         // "12 m". Nothing when all of it is asked for
std::string Reached(const economy::Goal& g);                       // "3 of 12 m", "40%"
}
