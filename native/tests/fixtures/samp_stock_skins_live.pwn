#include <open.mp>
main() {}
public OnGameModeInit() {
    AddPlayerClass(23,1910.64,-1395.5,19.5457,0.0,WEAPON_FIST,0,WEAPON_FIST,0,WEAPON_FIST,0);
    print("Aura stock skin fixture ready");
    return 1;
}
public OnPlayerSpawn(playerid) {
    new name[MAX_PLAYER_NAME+1];
    GetPlayerName(playerid,name,sizeof name);
    new model=23;
    if (!strcmp(name,"AuraSkinB")) {
        model=24;
        SetPlayerPos(playerid,1912.64,-1395.5,19.5457);
    }
    SetPlayerSkin(playerid,model);
    printf("AURA_SKIN SPAWN %d %s %d",playerid,name,model);
    return 1;
}
