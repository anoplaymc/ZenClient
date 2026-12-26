// ZenClient - everything the player can hold: shared by the game side (features_items.inl) and the menu (ui_items.inl).
#pragma once
#include "state.hpp"

struct GameItemDef {
    const char* key;      // ItemDefs.itemName of the game, or the PickRay field ("H_...") of the items it handles apart
    const char* name;
    const char* en;       // the game's own name, for the search
    int cat;
};

inline constexpr GameItemDef kGameItems[] = {
    // ---- weapons
    {"H_DSH", "Двустволка", "Double barrel shotgun", IT_Weapon},
    {"RegShotgun", "Одноствольный дробовик", "Single barrel shotgun", IT_Weapon},
    {"H_CR", "Арбалет", "Crossbow", IT_Weapon},
    {"Spray", "Перцовый баллончик", "Pepper spray", IT_Weapon},
    {"ElectricBaton", "Электрошокер-дубинка", "Electric baton", IT_Weapon},
    {"H_FT", "Морозная ловушка", "Freeze trap", IT_Weapon},
    {"H_PTRAP", "Ядовитая ловушка", "Poison trap", IT_Weapon},
    {"OrnamentFreeze", "Ёлочный шар: заморозка", "Ornament freeze", IT_Weapon},
    {"OrnamentBomb", "Ёлочный шар: бомба", "Ornament bomb", IT_Weapon},
    // ---- keys
    {"MasterKey", "Мастер-ключ", "Master key", IT_Key},
    {"PDKey", "Ключ от навесного замка", "Padlock key", IT_Key},
    {"RustyKey", "Ржавый ключ от замка", "Rusty padlock key", IT_Key},
    {"Code", "Код от замка", "Padlock code", IT_Key},
    {"SafeKey", "Ключ от сейфа", "Safe key", IT_Key},
    {"WPKey", "Ключ от оружейного шкафа", "Weapon key", IT_Key},
    {"CarKey", "Ключ от машины", "Car key", IT_Key},
    {"PlayKey", "Ключ от детского домика", "Playhouse key", IT_Key},
    {"CabinetKey", "Ключ от электрошкафа", "Cabinet key", IT_Key},
    {"SPKey", "Особый ключ", "Special key", IT_Key},
    {"SpiderKey", "Паучий ключ", "Spider key", IT_Key},
    // ---- tools
    {"Pliers", "Кусачки", "Cutting pliers", IT_Tool},
    {"Hammer", "Молоток", "Hammer", IT_Tool},
    {"Screwdriver", "Отвёртка", "Screwdriver", IT_Tool},
    {"Wrench", "Гаечный ключ", "Wrench", IT_Tool},
    {"ChainCutter", "Болторез", "Chain cutter", IT_Tool},
    {"Winch", "Ручка лебёдки", "Winch handle", IT_Tool},
    {"WheelCrank", "Вентиль", "Wheel crank", IT_Tool},
    {"Remote", "Пульт", "Remote control", IT_Tool},
    {"WoodenStick", "Деревянная палка", "Wooden stick", IT_Tool},
    // ---- parts
    {"Battery", "Батарейка", "Battery", IT_Part},
    {"CarBattery", "Аккумулятор", "Car battery", IT_Part},
    {"Engine", "Деталь двигателя", "Engine part", IT_Part},
    {"SparkPlug", "Свеча зажигания", "Spark plug", IT_Part},
    {"Gas", "Канистра бензина", "Gasoline can", IT_Part},
    {"RedCog", "Красная шестерёнка", "Red cogwheel", IT_Part},
    {"OrangeCog", "Оранжевая шестерёнка", "Orange cogwheel", IT_Part},
    {"Shotgun_Barrel", "Ствол дробовика", "Shotgun part barrel", IT_Part},
    {"Shotgun_Trigger", "Спуск дробовика", "Shotgun part trigger", IT_Part},
    {"Shotgun_Buttstock", "Приклад дробовика", "Shotgun part buttstock", IT_Part},
    {"Plank", "Доска", "Plank", IT_Part},
    {"Fuse", "Предохранитель", "Stabilizer fuse", IT_Part},
    {"RoboData", "Данные робота", "Robot data container", IT_Part},
    // ---- the rest
    {"Melon", "Арбуз", "Watermelon", IT_Other},
    {"Book", "Книга", "Book", IT_Other},
    {"Teddy", "Мишка Слендрины", "Slendrina's teddy", IT_Other},
    {"Meat", "Грязное мясо", "Dirty meat", IT_Other},
    {"BirdSeed", "Птичий корм", "Bird seed", IT_Other},
    {"Message", "Записка жертвы", "Victim's message", IT_Other},
    {"Piece1", "Кусок картины 1", "Piece of painting", IT_Other},
    {"Piece2", "Кусок картины 2", "Piece of painting", IT_Other},
    {"Piece3", "Кусок картины 3", "Piece of painting", IT_Other},
    {"Piece4", "Кусок картины 4", "Piece of painting", IT_Other},
    {"Vase", "Ваза Гренни", "Granny's vase", IT_Other},
    {"GRVase", "Ваза Деда", "Grandpa's vase", IT_Other},
    {"Vase2", "Ваза", "Vase", IT_Other},
    {"Rat", "Раненая крыса", "Injured rat", IT_Other},
};
inline constexpr int kGameItemCount = (int)(sizeof kGameItems / sizeof *kGameItems);
