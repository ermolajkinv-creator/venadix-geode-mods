#include "../src/terrain-outline.hpp"
#include <cassert>
#include <initializer_list>

using classic::TerrainOutline;
using classic::Span;

void box(TerrainOutline& outline,double left,double bottom,double right,double top) {
    outline.add({{left,bottom,0,1},{right,bottom,-1,0},{right,top,0,-1},{left,top,1,0}});
}

void expect(std::vector<Span> const& actual,std::initializer_list<Span> expected) {
    assert(actual.size()==expected.size());
    auto it=actual.begin();
    for (auto [from,to]:expected) {
        assert(std::abs(it->from-from)<.001 && std::abs(it->to-to)<.001);
        ++it;
    }
}

int main() {
    TerrainOutline arch;
    box(arch,0,0,30,30);
    box(arch,0,30,30,60);
    box(arch,60,0,90,60);
    box(arch,0,60,90,90);
    arch.prepare();
    expect(arch.exposed(0,30,1,0,0,-1,30),{});            // Joint in the left pillar
    expect(arch.exposed(0,60,1,0,0,1,90),{{30,60}});      // Lintel over the opening
    expect(arch.exposed(90,60,-1,0,0,1,90),{{30,60}});
    expect(arch.exposed(30,30,0,-1,-1,0,30),{{0,30}});    // Inside of the left pillar
    expect(arch.exposed(0,90,1,0,0,-1,90),{{0,90}});      // Outside of the lintel

    TerrainOutline overlapping;
    box(overlapping,0,0,90,30);
    box(overlapping,10,20,35,50);
    box(overlapping,25,15,40,52);
    box(overlapping,60,30,75,45);
    box(overlapping,90,30,100,40);                         // Point-only contact
    overlapping.prepare();
    expect(overlapping.exposed(0,30,1,0,0,-1,90),{{0,10},{40,60},{75,90}});

    double const diag=std::sqrt(.5);
    TerrainOutline slope;
    slope.add({{0,0,0,1},{30,0,-1,0},{30,30,diag,-diag}});
    slope.prepare();
    expect(slope.exposed(0,0,diag,diag,diag,-diag,30/diag),{{0,30/diag}});
    slope.add({{0,0,-diag,diag},{30,30,0,-1},{0,30,1,0}});
    slope.prepare();
    expect(slope.exposed(0,0,diag,diag,diag,-diag,30/diag),{});
    expect(slope.exposed(30,30,-diag,-diag,-diag,diag,30/diag),{});

    TerrainOutline column;
    box(column,0,0,30,180);
    box(column,15,60,45,90);
    column.prepare();
    expect(column.exposed(30,0,0,1,-1,0,180),{{0,60},{90,180}});
}
