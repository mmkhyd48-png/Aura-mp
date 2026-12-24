#include <open.mp>

main() {}

public OnGameModeInit()
{
    AddPlayerClass(7, 1958.0, 1343.0, 15.0, 0.0,
                   WEAPON_FIST, 0, WEAPON_FIST, 0, WEAPON_FIST, 0);
    AddStaticVehicle(411, 1960.0, 1343.0, 15.0, 0.0, 1, 1);
    Create3DTextLabel("Aura global label\nTest", 0xFFAA00FF, 1958.0, 1343.0, 16.0, 50.0, 0, false);
    return 1;
}

public OnPlayerSpawn(playerid)
{
    new details[2400];
    for (new i = 0; i < sizeof(details) - 1; ++i)
        details[i] = 'A';
    CreatePlayer3DTextLabel(playerid, "Aura player label", 0xAABBCCFF, 1958.0, 1343.0, 16.0, 50.0, INVALID_PLAYER_ID, INVALID_VEHICLE_ID, false);
    ShowPlayerDialog(playerid, 1, DIALOG_STYLE_MSGBOX, "Fragmentation test",
                     details, "OK", "");
    return 1;
}

public OnDialogResponse(playerid, dialogid, response, listitem, inputtext[])
{
    if (dialogid == 1 && response == 1)
        SendClientMessage(playerid, 0xFFFFFFFF, "Aura dialog response verified");
    return 1;
}
