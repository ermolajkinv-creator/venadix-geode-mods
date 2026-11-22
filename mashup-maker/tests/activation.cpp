#include "../src/activation.hpp"
#include <cassert>

using mashup::Activation;
using mashup::RowIds;

int main() {
    RowIds rows{"original","old-mix","local-section"};
    std::string active="original";
    auto read=[&] { return rows; };
    auto use=[&](std::string const& id) { active=id; return true; };

    // Jukebox leaves the original selected when its native Add succeeds.
    auto saved=mashup::saveAndUse(true,read,[&] {
        rows.insert("new-mix-same-title");
        return true;
    },use);
    assert(saved==Activation::Selected && active=="new-mix-same-title");

    // Rejected Add leaves the form open. A retry snapshots rows again.
    assert(mashup::saveAndUse(true,read,[] { return false; },use)==Activation::NoChange);
    assert(active=="new-mix-same-title");
    assert(mashup::saveAndUse(true,read,[&] { rows.insert("retry"); return true; },use)==Activation::Selected);
    assert(active=="retry");

    // A changed source, missing row/button or ambiguous change keeps the current song.
    assert(mashup::saveAndUse(false,read,[&] { rows.insert("unrelated"); return true; },use)==Activation::NoChange);
    assert(mashup::saveAndUse(true,read,[] { return true; },use)==Activation::SelectManually);
    assert(mashup::saveAndUse(true,read,[&] { rows.insert("hidden"); return true; },
        [](auto const&) { return false; })==Activation::SelectManually);
    assert(mashup::saveAndUse(true,read,[&] { rows.insert("mix"); rows.insert("other"); return true; },use)
        ==Activation::SelectManually);
    assert(active=="retry");
}
