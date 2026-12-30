// The box of the computer that controls a turret, a point more in height for its two fields and for the bar behind the chosen line,
// from Enhanced SC (MIT, (c) 2026 Joshhhuaaa; ETurretController.uc, DrawBox and DrawInfo): both are even above and below then.
#include "script.h"

namespace {

#define BORDER(top, height) \
    "2C " top " 16 93 92 00 p:ETurretController.DrawBox.xPos 2C BB 16 2C 09 16 92 92 00 p:ETurretController.DrawBox.YPos 2C " top " 16 2C " height " 16 16"
script::Patch g_upper{"ETurretController.DrawBox", BORDER("08", "3D"), BORDER("08", "3E")};
script::Patch g_lower{"ETurretController.DrawBox", BORDER("48", "11"), BORDER("48", "12")};

#define FIELD(top, height) \
    "p:ETurretController.DrawInfo.YPos 2C " top " 16 93 2C BB 90 2C 02 92 2C 09 26 16 16 16 2C " height " 19 00"
script::Patch g_upper_field{"ETurretController.DrawInfo", FIELD("08", "3D"), FIELD("08", "3E")};
script::Patch g_lower_field{"ETurretController.DrawInfo", FIELD("48", "11"), FIELD("48", "12")};

// the last of the place a tile goes to, and the tile
#define TILE(y, tile, height, from) \
    "p:ETurretController.DrawInfo.YPos 2C " y " 16 19 19 01 p:ETurretController.ELevel @5 04 01 p:EchelonLevelInfo.TGAME @3D 00 65 19 00 " \
    "p:ETurretController.DrawInfo.Canvas 19 19 01 p:ETurretController.ELevel @5 04 01 p:EchelonLevelInfo.TGAME @5 04 01 p:ETGAME." tile \
    " 1E f:" height " " from
#define BAR(name, y)                                                                                                                  \
    script::Patch name##_left{"ETurretController.DrawInfo", TILE(y, "tu_select_cote 1E f:8", "15", "1E f:8 1E f:0 1E f:-8"),           \
                              TILE(y, "tu_select_cote 1E f:8", "16", "1E f:8 1E f:0 1E f:-8")};                                       \
    script::Patch name##_middle{"ETurretController.DrawInfo", TILE(y, "tu_select_mil 00 p:ETurretController.DrawInfo.xLen", "15", "1E f:0"), \
                                TILE(y, "tu_select_mil 00 p:ETurretController.DrawInfo.xLen", "16", "1E f:0")};                       \
    script::Patch name##_right{"ETurretController.DrawInfo", TILE(y, "tu_select_cote 1E f:8", "15", "1E f:0 1E f:0 1E f:8"),           \
                               TILE(y, "tu_select_cote 1E f:8", "16", "1E f:0 1E f:0 1E f:8")};
BAR(g_deactivate, "15 16 2C 02 16")
BAR(g_disable, "2D 16 2C 02 16")
BAR(g_exit, "49 16")

}  // namespace
