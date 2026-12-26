// ZenClient - the list of game modes: rules shared by the game side (features_pvp.inl) and the menu (ui_pvp.inl).
#pragma once

enum GameModeId { GM_Duel, GM_OneShot, GM_Fog, GM_Duo, GM_Waves, GM_Time, GM_Survive, GM_Count };

struct GameModeDef {
    const char* name;
    const char* desc;
    bool granny;      // she takes part (in the waves: from kGrannyWave on)
    bool gun;         // shotguns: the player's and Grandpa's
    bool rounds;      // first to N wins
    bool health;      // health and damage matter
};

inline constexpr GameModeDef kGameModes[GM_Count] = {
    {"Дуэль с Дедом", "Вы и Дед в доме, у обоих дробовики. Убили Деда — очко вам, он убил вас — очко ему. Матч идёт до заданного числа побед.",
     false, true, true, true},
    {"Один выстрел", "Та же дуэль, но любое попадание смертельно: и ваше, и его. Кто первым увидел, тот и выиграл раунд.",
     false, true, true, false},
    {"Дуэль в тумане", "Дом затянут туманом самой игры: Деда видно только вблизи. Слушайте шаги и стреляйте первым.",
     false, true, true, true},
    {"Двое на одного", "Дед с дробовиком и Гренни с битой против вас. Очко за каждого убитого. Гренни убивает, если догонит.",
     true, true, true, true},
    {"Волны", "Каждая волна крепче прошлой: у врагов больше здоровья, через волну они быстрее, с 4-й волны приходит Гренни. У вас 3 жизни.",
     true, true, false, true},
    {"На время", "3 минуты: убейте Деда как можно больше раз. Ваша смерть не заканчивает игру, но съедает время.",
     false, true, false, true},
    {"Выживание", "Без оружия. Гренни и Дед с тростью ищут вас и каждую минуту ускоряются. Продержитесь как можно дольше. В укрытии время не идёт.",
     true, false, false, false},
};
inline constexpr int kGrannyWave = 4, kWaveLives = 3;
inline constexpr float kTimeAttack = 180.f;
