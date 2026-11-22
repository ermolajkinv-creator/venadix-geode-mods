#pragma once
#include "level-tools.hpp"
#include <vector>
#include <string>
#include <string_view>

namespace hub {
using namespace leveltools;
enum class Page { Level,Universal,Creator,Cosmetic,Speedhack,Icons,Labels,Shortcuts,Config,Search,Favourites };
enum class Config { Menu,Button,Theme,Language };
inline constexpr std::array pages{"Level","Universal","Creator","Cosmetic","Speedhack","Icon Effects","Labels","Shortcuts","Config","Search","Favourites"};
inline constexpr std::array pagesRu{"Уровень","Общие","Редактор","Оформление","Скорость","Цвета иконки","Надписи","Действия","Настройки","Поиск","Избранное"};
inline constexpr std::array<char const*,total> ru{
    "Ноуклип","Авто Safe Mode","Хитбоксы","Хитбоксы при смерти","След хитбокса","Стартовые позиции","Точный процент","Классический процент","Личный рекорд","Гравитация","Автопрактика","Подтверждать практику","Подтверждать рестарт","Мгновенный рестарт","Время респавна","Быстрый финиш","Скрыть игрока","Показать игрока","Мгновенное зеркало","Отключить зеркало","Таймер попытки","Номер попытки","Счётчик нажатий","Без тряски камеры","Автокликер","Удары в ноуклипе",
    "Ручной Safe Mode","Снег в меню","Показывать касания","Скрыть кнопку паузы","Скрыть интерфейс","Скрыть сетку","Без эффекта смерти","Без эффекта респавна","Без эффекта паука","Без кругов портала","Без следа волны","Без пульса волны","Без следа игрока","Без огня рывка","Основной цвет","Второй цвет","Цвет свечения","Цвет следа","Цвет следа волны","Цвет огня рывка","Скрыть надписи","Счётчик FPS","Счётчик CPS","Часы","Время сессии","Лучший забег","Перетаскивание","Скрыть кнопку","Запомнить позицию","В редакторе","В уровнях","На финише","Плавное движение","Менять скорость музыки","Только в игре","Открывать во время игры","Показывать поиск","Показывать избранное","Показывать действия",
    "Следовать за игроком","Музыка в плейтесте","Сетка поверх объектов","Линии триггеров","Линии длительности","Информация об объекте","Предпросмотр частиц","Предпросмотр анимаций","Скрыть фон редактора","Запись порядка","Точность StartPos","Мелкий шаг сетки","Автоповтор","Авточекпоинты","Без лимита песен","Отключить музыку меню","Сторона кнопки паузы","Быстрый сброс практики","Без пульса орбов","Без эффекта гравитации","Включить силуэты","Отключить силуэты","Сплошной след волны","Толщина следа волны","Без молний","Цвет силуэта","Своя надпись","Автозагрузка песни","Высота тона","Индикатор помощи","Точность ноуклипа"
};
inline std::string fold(std::string_view s) {
    std::string out;
    for (size_t i=0;i<s.size();++i) {
        unsigned char c=s[i];
        if (c>='A' && c<='Z') c+=32;
        if (c==0xd0 && i+1<s.size()) {
            unsigned char n=s[i+1];
            if (n==0x81 || (n>=0x90 && n<=0xaf)) {
                unsigned cp=n==0x81 ? 0x451 : 0x430+(n-0x90);
                out+=char(0xc0|(cp>>6)); out+=char(0x80|(cp&63)); ++i; continue;
            }
        }
        out+=char(c);
    }
    return out;
}
inline std::vector<Tool> tools(Page p,Config config,std::string_view query,std::array<bool,total> const& fav) {
    switch (p) {
        case Page::Universal: return {safe,manualSafe,snow,touches,hidePause,fastEnd,autoSong,pitchShift,nativeRetry,nativeChecks,songLimit,menuMute,flipPause,fastReset};
        case Page::Creator: return {editorClean,editorGrid,gridTop,followEditor,testMusic,objectInfo,hideEditorBg,smallStep,effectLines,durationLines,previewParticles,previewAnimations,preciseStarts,recordOrder};
        case Page::Cosmetic: return {noDeath,noSpawn,noWave,noPulse,noCircles,noSpider,noTrail,noDash,noShake,hidePlayer,showPlayer,noOrbPulse,gravityFx,ghostOn,ghostOff,solidWave,waveSize,noLightning};
        case Page::Icons: return {primary,secondary,glow,trailColor,waveColor,dashColor,ghostColor};
        case Page::Labels: return {hideStats,indicator,fps,cps,accuracy,leveltools::clock,attempts,sessionTime,bestRun,timer,noclipHits,clicks,best,precise,classic,gravity,customLabel};
        case Page::Config:
            if (config==Config::Button) return {drag,remember,hideV,inEditor,inLevel,inResults,smooth};
            if (config==Config::Menu) return {openInLevel,enableSearch,enableFaves,enableShortcuts};
            return {};
        case Page::Speedhack: return {speedMusic,gameOnly};
        case Page::Shortcuts: return {};
        default: break;
    }
    std::vector<Tool> result;
    auto needle=fold(query);
    for (int i=0;i<total;++i) {
        if (p==Page::Level && i>noclipHits) break;
        if (p==Page::Favourites && !fav[i]) continue;
        if (p==Page::Search && fold(entries[i].title).find(needle)==std::string::npos &&
            fold(ru[i]).find(needle)==std::string::npos && std::string_view(entries[i].key).find(needle)==std::string_view::npos) continue;
        result.push_back(static_cast<Tool>(i));
    }
    return result;
}
inline constexpr float panelWidth=482,panelHeight=282;
inline float panelFit(float width,float height) {
    // At least one edge has room for the screen-anchored back arrow.
    float arrowRoom=std::max((width-68)/panelWidth,(height-68)/panelHeight);
    return std::min({1.f,(width-8)/panelWidth,(height-12)/panelHeight,arrowRoom});
}
inline int hit(float x,float y,float height,int count,int columns=2) {
    if (!(x>=0 && x<170*columns && y>0 && y<=height)) return -1;
    int i=columns*int((height-y)/27)+int(x/170);
    return i<count ? i : -1;
}
}
