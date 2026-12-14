#include <open.mp>

main() {}

public OnGameModeInit()
{
    AddPlayerClass(7, 1958.0, 1343.0, 15.0, 0.0,
                   WEAPON_FIST, 0, WEAPON_FIST, 0, WEAPON_FIST, 0);
    AddStaticVehicle(411, 1960.0, 1343.0, 15.0, 0.0, 1, 1);
    return 1;
}

public OnPlayerSpawn(playerid)
{
    new details[2400];
    for (new i = 0; i < sizeof(details) - 1; ++i)
        details[i] = 'A';
    ShowPlayerDialog(playerid, 1, DIALOG_STYLE_MSGBOX, "Fragmentation test",
                     details, "OK", "");
    return 1;
}
