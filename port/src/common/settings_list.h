#pragma once
#include <functional>
#include <string>
#include <vector>

// the Recomp Settings page, as data: what each row is called, the values it steps through and how it is read and set.
// Names, hints and values are in English here; the page shows them in the language in use (common/language.h)
namespace uc::settings {

enum class Page { Hub, Display, Graphics, Controls, Game, MoveKeys, CombatKeys, WeaponKeys, OtherKeys, Count };

inline constexpr const char* kBrightness = "BRIGHTNESS";  // the row a reference picture is shown for

struct Row {
    const char* name;
    const char* hint;
    std::function<std::vector<std::string>()> values;  // empty: the row opens a page, or binds a key
    std::function<int()> get;                          // the index of the value in use
    std::function<void(int)> set;
    int original = 0;                                  // the index Defaults picks
    Page opens = Page::Count;
    int key = -1;                                      // keys::Actions index
};

const char* Title(Page page);
std::vector<Row> Rows(Page page);  // what this PC has: no Reflex without an NVIDIA GPU
void Closed(Page page);            // saves, and moves the window where the display settings now say

}  // namespace uc::settings
