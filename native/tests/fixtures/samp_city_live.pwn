#include <open.mp>
main() {}
public OnGameModeInit(){
  AddPlayerClass(7,1910.64,-1395.5,19.5457,0.0,WEAPON_FIST,0,WEAPON_FIST,0,WEAPON_FIST,0);
  return 1;
}
public OnPlayerSpawn(playerid){
  new name[MAX_PLAYER_NAME+1];GetPlayerName(playerid,name,sizeof name);
  new Float:x=1892.37, Float:y=-1515.5, Float:z=7.59404;
  if(!strcmp(name,"AuraSF",true)){x=-1951.67;y=605.585;z=34.0156;}
  if(!strcmp(name,"AuraLV",true)){x=2046.19;y=1302.69;z=9.67188;}
  if(!strcmp(name,"AuraCounty",true)){x=119.485;y=97.1484;z=1.42969;}
  SetPlayerPos(playerid,x,y,z);
  printf("AURA_CITY SPAWN %s %.2f %.2f %.2f",name,x,y,z);
  return 1;
}
