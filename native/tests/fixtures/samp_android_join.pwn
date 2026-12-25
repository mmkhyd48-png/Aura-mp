#include <open.mp>
new bool:AuraSpawned[MAX_PLAYERS], bool:AuraSynced[MAX_PLAYERS], bool:AuraMoved[MAX_PLAYERS];
new Float:AuraOrigin[MAX_PLAYERS][3];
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
    AuraSpawned[playerid] = false;
    AuraSynced[playerid] = false;
    AuraMoved[playerid] = false;
    return 1;
}
public OnPlayerSpawn(playerid) {
    new name[MAX_PLAYER_NAME+1];
    GetPlayerName(playerid, name, sizeof name);
    printf("AURA_JOIN SPAWN %d %s", playerid, name);
    GetPlayerPos(playerid, AuraOrigin[playerid][0], AuraOrigin[playerid][1], AuraOrigin[playerid][2]);
    AuraSpawned[playerid] = true;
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

// Only the disposable local acceptance server observes movement.
public OnPlayerUpdate(playerid) {
    if (!AuraSpawned[playerid]) return 1;
    if (!AuraSynced[playerid]) {
        AuraSynced[playerid] = true;
        printf("AURA_JOIN SYNC %d", playerid);
    }
    new Float:x, Float:y, Float:z;
    GetPlayerPos(playerid, x, y, z);
    new Float:dx = x - AuraOrigin[playerid][0], Float:dy = y - AuraOrigin[playerid][1];
    if (!AuraMoved[playerid] && dx*dx + dy*dy > 0.25) {
        AuraMoved[playerid] = true;
        printf("AURA_JOIN MOVE %d %.2f %.2f %.2f", playerid, x, y, z);
    }
    return 1;
}
