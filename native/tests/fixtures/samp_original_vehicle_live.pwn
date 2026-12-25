#include <open.mp>
new AuraCar;
new bool:Moved[MAX_PLAYERS];
new bool:Teleported[MAX_PLAYERS];
new bool:MoveAfterTeleport[MAX_PLAYERS];
main(){}
public OnGameModeInit(){
 AddPlayerClass(7,1910.64,-1395.5,19.5457,0.0,WEAPON_FIST,0,WEAPON_FIST,0,WEAPON_FIST,0);
 AuraCar=CreateVehicle(411,1910.64,-1395.5,19.5457,270.0,3,5,-1);
 CreateVehicle(400,1910.64,-1391.5,19.5457,270.0,1,2,-1);
 return 1;
}
forward AuraSeat(playerid);
forward AuraReposition(playerid);
public AuraSeat(playerid){
 if(IsPlayerConnected(playerid)){
     PutPlayerInVehicle(playerid,AuraCar,0);
     SetTimerEx("AuraReposition",1500,false,"i",playerid);
 }
 return 1;
}
public AuraReposition(playerid){
 if(IsPlayerConnected(playerid)&&GetPlayerVehicleID(playerid)==AuraCar){
  SetVehiclePos(AuraCar,1915.64,-1395.5,20.1);
  SetVehicleZAngle(AuraCar,270.0);
  Teleported[playerid]=true;
  printf("AURA_CAR TELEPORT %d",playerid);
 }
 return 1;
}
public OnPlayerSpawn(playerid){
 Moved[playerid]=false;
 Teleported[playerid]=false;MoveAfterTeleport[playerid]=false;
 SetTimerEx("AuraSeat",500,false,"i",playerid);
 return 1;
}
public OnVehicleStreamIn(vehicleid,forplayerid){
 printf("AURA_CAR STREAM %d model %d",vehicleid,GetVehicleModel(vehicleid));return 1;
}
public OnPlayerUpdate(playerid){
 if(GetPlayerVehicleID(playerid)!=AuraCar)return 1;
 new Float:x,Float:y,Float:z;
 GetVehiclePos(AuraCar,x,y,z);
 if(Teleported[playerid]&&!MoveAfterTeleport[playerid]&&x>1916.0&&x<1925.0){
  MoveAfterTeleport[playerid]=true;printf("AURA_CAR MOVE_AFTER_TELEPORT %.2f %.2f %.2f",x,y,z);
 }
 if(!Moved[playerid]&&(x-1910.64)*(x-1910.64)+(y+1395.5)*(y+1395.5)>0.25){
  Moved[playerid]=true;printf("AURA_CAR MOVE %.2f %.2f %.2f",x,y,z);
 }
 return 1;
}
