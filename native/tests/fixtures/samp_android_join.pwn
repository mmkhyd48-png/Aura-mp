#include <open.mp>
main() {}
public OnGameModeInit() {
    AddPlayerClass(7, 1600.0, -2500.0, 13.55, 0.0, WEAPON_FIST, 0, WEAPON_FIST, 0, WEAPON_FIST, 0);
    print("Aura join fixture initialized");
    return 1;
}
public OnPlayerConnect(playerid) {
    new name[MAX_PLAYER_NAME+1];
    GetPlayerName(playerid, name, sizeof name);
    printf("AURA_JOIN CONNECT %d %s", playerid, name);
    return 1;
}
public OnPlayerSpawn(playerid) {
    new name[MAX_PLAYER_NAME+1];
    GetPlayerName(playerid, name, sizeof name);
    printf("AURA_JOIN SPAWN %d %s", playerid, name);
    SendClientMessage(playerid, 0x33FF55FF, "Aura local SA-MP connection verified!");
    ShowPlayerDialog(playerid, 3, DIALOG_STYLE_MSGBOX, "SA-MP connected", "Actual local open.mp server accepted your Aura MP session.", "OK", "");
    return 1;
}
public OnDialogResponse(playerid, dialogid, response, listitem, inputtext[]) {
    if (dialogid == 3 && response) {
       printf("AURA_JOIN DIALOG RESPONSE %d", playerid);
       SendClientMessage(playerid, 0x33FF55FF, "Dialog acknowledged on the server.");
    }
    return 1;
}
