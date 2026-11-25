#include "../src/prompt.hpp"
#include <cassert>

int main() {
    using namespace styles::prompt;
    auto r=parse("ОТ #FE807F К МЯТНОМУ, СВЕРХУ ВНИЗ, МНОГО ЗВЁЗД, БЕЗ ГЛОУ");
    assert(r && r->vertical && r->stars && r->glow==0 && r->density==4 && r->to.r==254 && r->from.g==244);
    auto other=parse("green to #0000ff, crystals, grid, no pulse");
    assert(other && other->crystals && other->grid && other->from.g==222 && other->to.b==255 && other->pulse==false);
    auto winter=parse("зимний градиент без кристаллов"); assert(winter && !winter->crystals);
    assert(!parse("") && !parse("непонятное описание") && !parse("#12XYZ7"));
    assert(parse("top to bottom, blue to white")->from.r==247);
    assert(!parse("solid amber")->gradient && parse("сильное свечение")->glow==2);
}
