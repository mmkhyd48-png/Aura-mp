#include <open.mp>
#define STOP_COUNT (5)
new Float:Stops[STOP_COUNT][3] = {
    {1910.64,-1395.5,19.5457},
    {-1951.67,605.585,34.0156},
    {2046.19,1302.69,9.67188},
    {119.485,97.1484,1.42969},
    {1910.64,-1395.5,19.5457}
};
new StopIndex[MAX_PLAYERS], bool:Arrived[MAX_PLAYERS], bool:Moved[MAX_PLAYERS], bool:ManualAdvance[MAX_PLAYERS];
new Float:Origin[MAX_PLAYERS][3];
main(){}
public OnGameModeInit(){
    AddPlayerClass(7,Stops[0][0],Stops[0][1],Stops[0][2],0.0,WEAPON_FIST,0,WEAPON_FIST,0,WEAPON_FIST,0);
    print("AURA_REGIONS fixture ready");
    return 1;
}
public OnPlayerConnect(playerid){
    StopIndex[playerid]=-1;
    new name[MAX_PLAYER_NAME+1];GetPlayerName(playerid,name,sizeof name);
    ManualAdvance[playerid]=!strcmp(name,"AuraTouchRoute");
    printf("AURA_REGIONS CONNECT %d",playerid);
    return 1;
}
public OnPlayerSpawn(playerid){
    StopIndex[playerid]=0;Arrived[playerid]=false;Moved[playerid]=false;
    printf("AURA_REGIONS SPAWN %d",playerid);
    return 1;
}
forward AuraNextStop(playerid,oldStop);
public AuraNextStop(playerid,oldStop){
    if(!IsPlayerConnected(playerid)||StopIndex[playerid]!=oldStop)return 1;
    new next=oldStop+1;
    if(next>=STOP_COUNT)return 1;
    StopIndex[playerid]=next;Arrived[playerid]=false;Moved[playerid]=false;
    SetPlayerPos(playerid,Stops[next][0],Stops[next][1],Stops[next][2]);
    SetPlayerFacingAngle(playerid,0.0);
    SetCameraBehindPlayer(playerid);
    printf("AURA_REGIONS TELEPORT %d %d",playerid,next);
    TogglePlayerControllable(playerid,true);
    return 1;
}
public OnPlayerUpdate(playerid){
    new stop=StopIndex[playerid];
    if(stop<0||stop>=STOP_COUNT)return 1;
    new Float:x,Float:y,Float:z;
    GetPlayerPos(playerid,x,y,z);
    new Float:dx=x-Stops[stop][0],Float:dy=y-Stops[stop][1];
    if(!Arrived[playerid]&&dx*dx+dy*dy<4.0&&floatabs(z-Stops[stop][2])<1.2){
        Arrived[playerid]=true;
        Origin[playerid][0]=x;Origin[playerid][1]=y;Origin[playerid][2]=z;
        printf("AURA_REGIONS ARRIVED %d %d %.2f %.2f %.2f",playerid,stop,x,y,z);
        return 1;
    }
    if(Arrived[playerid]&&!Moved[playerid]){
        dx=x-Origin[playerid][0];dy=y-Origin[playerid][1];
        if(dx*dx+dy*dy>0.25&&dx*dx+dy*dy<100.0&&floatabs(z-Stops[stop][2])<1.2){
            Moved[playerid]=true;
            printf("AURA_REGIONS WALK %d %d %.2f %.2f %.2f",playerid,stop,x,y,z);
            if(stop+1<STOP_COUNT){
                TogglePlayerControllable(playerid,false);
                SetTimerEx("AuraNextStop",ManualAdvance[playerid]?90000:2000,false,"ii",playerid,stop);
            }else printf("AURA_REGIONS COMPLETE %d",playerid);
        }
    }
    return 1;
}
public OnRconCommand(cmd[]){
    if(strcmp(cmd,"aura_next"))return 0;
    for(new i=0;i<MAX_PLAYERS;i++)
        if(IsPlayerConnected(i)&&ManualAdvance[i]&&Moved[i]&&StopIndex[i]>=0&&StopIndex[i]<STOP_COUNT-1)
            AuraNextStop(i,StopIndex[i]);
    return 1;
}
