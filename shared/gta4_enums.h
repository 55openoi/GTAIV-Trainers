#pragma once
#include <cstdint>
#include <cstddef>

namespace gta4 {

struct VehicleEntry {
    const char* category;
    const char* categoryEn;
    const char* name;
    const char* nameEn;
    const char* model;
    uint32_t hash;
    uint8_t epMask; // bit0=IV, bit1=TLAD, bit2=TBoGT (verified from common/data/vehicles.ide)

    constexpr const char* DisplayName(bool en) const { return en ? nameEn : name; }
    constexpr const char* DisplayCategory(bool en) const { return en ? categoryEn : category; }
};

constexpr uint8_t EP_IV    = 1u << 0;
constexpr uint8_t EP_TLAD  = 1u << 1;
constexpr uint8_t EP_TBOGT = 1u << 2;
constexpr uint8_t EP_ALL   = EP_IV | EP_TLAD | EP_TBOGT;
constexpr uint8_t EP_DLC   = EP_TLAD | EP_TBOGT;

struct WeaponEntry {
    const char* category;
    const char* categoryEn;
    const char* name;
    const char* nameEn;
    uint32_t id;
    uint32_t ammo;
};

struct TeleportEntry {
    const char* name;
    const char* nameEn;
    float x, y, z;
    bool useGroundZ;

    constexpr const char* DisplayName(bool en) const { return en ? nameEn : name; }
};

struct WeatherEntry {
    const char* name;
    const char* nameEn;
    uint32_t id;

    constexpr const char* DisplayName(bool en) const { return en ? nameEn : name; }
};

inline constexpr const char* kVehCatFilterZh[] = { "全部", "超级跑车", "经典肌肉", "摩托车", "警用特种", "直升机船" };
inline constexpr const char* kVehCatFilterEn[] = { "All",  "Super & Sports", "Muscle & Sedans", "Motorcycles", "Police & Military", "Helis & Boats" };

inline constexpr VehicleEntry kVehicles[] = {
    // Super / Sports
    {"超级跑车", "Super & Sports", "炼狱魔 (Infernus)",     "Infernus",              "infernus",   0x18F25AC7, EP_ALL},
    {"超级跑车", "Super & Sports", "特里莫 (Turismo)",      "Turismo",               "turismo",    0x8EF34547, EP_ALL},
    {"超级跑车", "Super & Sports", "彗星 (Comet)",          "Comet",                 "comet",      0x3F637729, EP_ALL},
    {"超级跑车", "Super & Sports", "超级GT (Super GT)",     "Super GT",              "supergt",    0x6C9962A9, EP_ALL},
    {"超级跑车", "Super & Sports", "女妖 (Banshee)",        "Banshee",               "banshee",    0xC1E908D2, EP_ALL},
    {"超级跑车", "Super & Sports", "风情 (Coquette)",       "Coquette",              "coquette",   0x067BC037, EP_ALL},
    {"超级跑车", "Super & Sports", "王者RS (Sultan RS)",    "Sultan RS",             "sultanrs",   0xEE6024BC, EP_ALL},
    {"超级跑车", "Super & Sports", "子弹GT (Bullet GT)",    "Bullet GT (TBoGT)",     "bullet",     0x9AE6DDA1, EP_TBOGT},
    {"超级跑车", "Super & Sports", "F620 (TBoGT)",          "F620 (TBoGT)",          "f620",       0xDCBCBE48, EP_TBOGT},
    {"超级跑车", "Super & Sports", "超级钻石 (SuperD)",     "Super Diamond (TBoGT)", "superd",     0x42F2ED16, EP_TBOGT},
    // Muscle / Sedans / SUV
    {"经典肌肉", "Muscle & Sedans", "公爵 (Dukes)",          "Dukes",                 "dukes",      0x2B26F456, EP_ALL},
    {"经典肌肉", "Muscle & Sedans", "狂飙 (Ruiner)",         "Ruiner",                "ruiner",     0xF26CEFF9, EP_ALL},
    {"经典肌肉", "Muscle & Sedans", "军刀GT (Sabre GT)",     "Sabre GT",              "sabregt",    0x9B909C94, EP_ALL},
    {"经典肌肉", "Muscle & Sedans", "猛牛 (Buffalo)",        "Buffalo (TBoGT)",       "buffalo",    0xEDD516C6, EP_TBOGT},
    {"经典肌肉", "Muscle & Sedans", "坦帕 (Tampa)",          "Tampa (DLC)",           "tampa",      0x39F9C898, EP_DLC},
    {"经典肌肉", "Muscle & Sedans", "风神 (Futo)",           "Futo",                  "futo",       0x7836CE2F, EP_ALL},
    {"经典肌肉", "Muscle & Sedans", "爱国者 (Patriot)",      "Patriot",               "patriot",    0xCFCFEB3B, EP_ALL},
    {"经典肌肉", "Muscle & Sedans", "沙夫特2 (Schafter2)",   "Schafter 2 (TBoGT)",    "schafter2",  0xB52B5113, EP_TBOGT},
    {"经典肌肉", "Muscle & Sedans", "至尊 (Cognoscenti)",    "Cognoscenti",           "cognoscenti",0x86FE0B60, EP_ALL},
    {"经典肌肉", "Muscle & Sedans", "加长礼车 (Stretch)",    "Stretch",               "stretch",    0x8B13F083, EP_ALL},
    // Motorcycles
    {"摩托车",   "Motorcycles",     "NRG 900",               "NRG 900",               "nrg900",     0x47B9138A, EP_ALL},
    {"摩托车",   "Motorcycles",     "PCJ 600",               "PCJ 600",               "pcj",        0xC9CEAF06, EP_ALL},
    {"摩托车",   "Motorcycles",     "桑切斯越野 (Sanchez)",  "Sanchez",               "sanchez",    0x2EF89E46, EP_ALL},
    {"摩托车",   "Motorcycles",     "阿库马 (Akuma)",        "Akuma (TBoGT)",         "akuma",      0x63ABADE7, EP_TBOGT},
    {"摩托车",   "Motorcycles",     "801RR (Bati2)",         "Bati 2 (DLC)",          "bati2",      0xCADD5D2D, EP_DLC},
    {"摩托车",   "Motorcycles",     "白鸟 (Hakuchou)",       "Hakuchou (DLC)",        "hakuchou",   0x4B6C568A, EP_DLC},
    {"摩托车",   "Motorcycles",     "双缸 (Double T)",       "Double T (DLC)",        "double",     0x9C669788, EP_DLC},
    {"摩托车",   "Motorcycles",     "魔法师 (Hexer)",        "Hexer (DLC)",           "hexer",      0x11F76C14, EP_DLC},
    {"摩托车",   "Motorcycles",     "警用摩托 (Police Bike)","Police Bike (TBoGT)",   "policeb",    0xFDEFAEC3, EP_TBOGT},
    // Police / Military / Heavy
    {"警用特种", "Police & Military","装甲车 (APC)",         "APC (TBoGT)",           "apc",        0x2189D250, EP_TBOGT},
    {"警用特种", "Police & Military","FIB 水牛 (FBI)",       "FIB Buffalo",           "fbi",        0x432EA949, EP_ALL},
    {"警用特种", "Police & Military","警车1 (Police Cruiser)","Police Cruiser",       "police",     0x79FBB0C5, EP_ALL},
    {"警用特种", "Police & Military","警车2 (Police Patrol)","Police Patrol",         "police2",    0x9F05F101, EP_ALL},
    {"警用特种", "Police & Military","特警巡洋舰 (Police3)", "Police Stinger (TBoGT)","police3",    0x71FA16EA, EP_TBOGT},
    {"警用特种", "Police & Military","刺钉警车 (Police4)",   "Police Buffalo (TBoGT)","police4",    0x8A63C7B9, EP_TBOGT},
    {"警用特种", "Police & Military","国安局 (NOOSE)",       "NOOSE Cruiser",         "noose",      0x08DE2A8B, EP_ALL},
    {"警用特种", "Police & Military","警用防暴车 (Enforcer)","NOOSE Enforcer",        "nstockade",  0x71EF6313, EP_ALL},
    {"警用特种", "Police & Military","消防车 (Firetruck)",   "Fire Truck",            "firetruk",   0x73920F8E, EP_ALL},
    {"警用特种", "Police & Military","救护车 (Ambulance)",   "Ambulance",             "ambulance",  0x45D56ADA, EP_ALL},
    // Helicopters & Boats
    {"直升机船", "Helis & Boats",   "歼灭者 (Annihilator)",  "Annihilator",           "annihilator",0x31F0B376, EP_ALL},
    {"直升机船", "Helis & Boats",   "秃鹰 (Buzzard)",        "Buzzard (TBoGT)",       "buzzard",    0x2F03547B, EP_TBOGT},
    {"直升机船", "Helis & Boats",   "小蛮牛 (Maverick)",     "Maverick",              "maverick",   0x9D0450CA, EP_ALL},
    {"直升机船", "Helis & Boats",   "警用直升机 (Polmav)",   "Police Maverick",       "polmav",     0x1517D4D9, EP_ALL},
    {"直升机船", "Helis & Boats",   "Swift 直升机",          "Swift (TBoGT)",         "swift",      0xEBC24DF2, EP_TBOGT},
    {"直升机船", "Helis & Boats",   "天钩吊机 (Skylift)",    "Skylift (TBoGT)",       "skylift",    0x3E48BF23, EP_TBOGT},
    {"直升机船", "Helis & Boats",   "Jetmax 快艇",           "Jetmax",                "jetmax",     0x33581161, EP_ALL},
    {"直升机船", "Helis & Boats",   "走私者快艇 (Smuggler)", "Smuggler (TBoGT)",      "smuggler",   0x38527DEC, EP_TBOGT},
};

inline constexpr WeaponEntry kWeapons[] = {
    {"近战投掷", "Melee & Thrown", "棒球棍 (Baseball Bat)",     "Baseball Bat",           1,  1},
    {"近战投掷", "Melee & Thrown", "战斗匕首 (Knife)",          "Knife",                  3,  1},
    {"近战投掷", "Melee & Thrown", "手雷 (Grenade)",            "Grenade",                4,  50},
    {"近战投掷", "Melee & Thrown", "燃烧瓶 (Molotov)",          "Molotov",                5,  50},
    {"近战投掷", "Melee & Thrown", "土制炸弹 (Pipe Bomb)",      "Pipe Bomb",              28, 50},
    {"近战投掷", "Melee & Thrown", "粘性炸弹 (Sticky Bomb)",    "Sticky Bomb",            36, 50},
    {"手枪",     "Pistols",        "标准手枪 (Pistol)",         "Pistol",                 7,  500},
    {"手枪",     "Pistols",        "沙漠之鹰 (Desert Eagle)",   "Combat Pistol / Deagle", 9,  500},
    {"手枪",     "Pistols",        "全自动9mm (Auto 9mm)",      "Auto 9mm (TBoGT)",       27, 500},
    {"手枪",     "Pistols",        ".44 左轮/大威力 (Pistol44)","Pistol .44 (TBoGT)",     29, 500},
    {"冲锋霰弹", "SMG & Shotguns", "泵动霰弹 (Pump Shotgun)",   "Pump Shotgun",           10, 300},
    {"冲锋霰弹", "SMG & Shotguns", "战斗霰弹 (Combat Shotgun)", "Combat Shotgun",         11, 300},
    {"冲锋霰弹", "SMG & Shotguns", "黄金冲锋枪 (Golden Uzi)",   "Gold SMG (TBoGT)",       33, 999},
    {"冲锋霰弹", "SMG & Shotguns", "P-90 (TBoGT)",              "Assault SMG / P90",      32, 999},
    {"冲锋霰弹", "SMG & Shotguns", "AA-12 常规 (TBoGT)",        "Auto Shotgun (TBoGT)",   31, 300},
    {"冲锋霰弹", "SMG & Shotguns", "AA-12 爆裂弹 (TBoGT)",      "Exp Shotgun (TBoGT)",    30, 300},
    {"步枪重武", "Rifles & Heavy", "AK-47",                     "Assault Rifle (AK-47)",  14, 999},
    {"步枪重武", "Rifles & Heavy", "M4 卡宾枪",                 "Carbine Rifle (M4)",     15, 999},
    {"步枪重武", "Rifles & Heavy", "M249 轻机枪 (TBoGT)",       "Advanced MG / M249",     34, 999},
    {"步枪重武", "Rifles & Heavy", "战斗狙击 (Combat Sniper)",  "Combat Sniper",          17, 200},
    {"步枪重武", "Rifles & Heavy", "爆裂狙击 (Exp Sniper)",     "Advanced Sniper (Exp)",  35, 200},
    {"步枪重武", "Rifles & Heavy", "火箭筒 (RPG)",              "RPG Launcher",           18, 50},
    {"步枪重武", "Rifles & Heavy", "榴弹发射器 (Grenade Laun.)","Grenade Launcher",       21, 50},
    {"装备",     "Gear",           "降落伞 (Parachute TBoGT)",  "Parachute (TBoGT)",      41, 1},
};

inline const char* GetWeaponDisplayName(int32_t weaponId, bool en = false) {
    if (weaponId == 0) return en ? "Unarmed" : "空手 (Unarmed)";
    for (const auto& w : kWeapons) {
        if (static_cast<int32_t>(w.id) == weaponId) return en ? w.nameEn : w.name;
    }
    switch (weaponId) {
        case 2:  return en ? "Pool Cue"             : "台球杆 (Pool Cue)";
        case 12: return "Micro Uzi";
        case 13: return "MP5";
        case 16: return en ? "Sniper Rifle"         : "狙击步枪 (Sniper Rifle)";
        case 24: return en ? "Automatic Pistol"     : "格洛克/自动手枪";
        case 25: return en ? "Sawed-Off (TLAD)"     : "短管霰弹 (Sawed-Off TLAD)";
        case 26: return en ? "Sweeper (TLAD)"       : "街头清道夫 (Sweeper TLAD)";
        case 37: return en ? "Special SMG / Rifle"  : "镀金SMG / 特殊步枪";
        default: return en ? "Other Weapon"         : "其他武器";
    }
}

inline constexpr TeleportEntry kTeleports[] = {
    {"布罗克安全屋大街 (Broker Safehouse)",   "Broker Safehouse",       896.0f,  -497.0f,  19.5f, true},
    {"中公园东安全屋 (Middle Park East)",     "Middle Park East Apt",   104.0f,   855.0f,  48.0f, true},
    {"北木安全屋 (Northwood Loft)",          "Northwood Loft",        -418.0f,  1472.0f,  42.0f, true},
    {"波汉安全屋大街 (Bohan Safehouse)",      "Bohan Safehouse",        592.0f,  1398.0f,  21.0f, true},
    {"奥尔德尼安全屋 (Alderney Safehouse)",  "Alderney Safehouse",    -960.0f,   895.0f,  23.0f, true},
    {"时代广场路面 (Star Junction)",         "Star Junction",         -245.0f,   250.0f,  21.0f, true},
    {"中央公园广场 (Middle Park)",           "Middle Park Plaza",     -145.0f,   650.0f,  28.0f, true},
    {"帝国大厦顶层 (Rotterdam Tower Top)",   "Rotterdam Tower Top",   -278.0f,   -97.0f, 386.5f, false},
    {"幸福女神岛广场 (Statue Island)",       "Statue of Happiness",   -610.0f,  -750.0f,  36.0f, true},
    {"国际机场跑道 (Airport Runway)",        "Francis Intl. Runway",  2300.0f,   380.0f,   9.5f, true},
    {"观光直升机坪 (Higgins Helitours)",      "Higgins Helitours",      465.0f,  -680.0f,   8.0f, true},
    {"阿冈昆南部警局 (Suffolk LCPD)",         "Suffolk LCPD",           100.0f,  -670.0f,  21.0f, true},
    {"布鲁西车库门口 (Brucie's Garage)",      "Brucie's Garage",        892.0f,  -150.0f,  19.5f, true},
    {"自由城医院门口 (Lancet Hospital)",      "Lancet Hospital",        125.0f,  -170.0f,  21.0f, true},
    {"奥尔德尼工业港 (Port Tudor)",         "Port Tudor",           -1150.0f,  -450.0f,   8.5f, true},
};

inline constexpr WeatherEntry kWeathers[] = {
    {"晴朗无云 (Extra Sunny)", "Extra Sunny", 0},
    {"晴天 (Sunny)",           "Sunny",       1},
    {"大风晴天 (Sunny Windy)", "Sunny Windy", 2},
    {"多云 (Cloudy)",          "Cloudy",      3},
    {"下雨 (Rain)",            "Rain",        4},
    {"小雨 (Drizzle)",         "Drizzle",     5},
    {"大雾 (Foggy)",           "Foggy",       6},
    {"雷暴 (Lightning)",       "Lightning",   7},
};

} // namespace gta4
