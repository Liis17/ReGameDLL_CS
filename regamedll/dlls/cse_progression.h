#pragma once

#include "../../../../game_shared/cse_protocol.h"

class CBasePlayer;
class CBasePlayerItem;
class CBasePlayerWeapon;
class CGrenade;
class CWShield;

void CSE_ServerInit( void );
void CSE_ServerReset( void );
void CSE_ServerClientReady( CBasePlayer *pPlayer );
void CSE_ServerUserInfoChanged( CBasePlayer *pPlayer, const char *infoBuffer );
void CSE_ServerRoundResult( int winner, int roundNumber );
void CSE_ServerObjective( int objective, CBasePlayer *pActor );
void CSE_ServerItemPickedUp( CBasePlayerItem *pItem, CBasePlayer *pPlayer );
void CSE_ServerItemDropped( CBasePlayerItem *pItem );
void CSE_ServerPlayerVariant( CBasePlayerWeapon *pWeapon, const char *playerModel = nullptr );
void CSE_ServerTransferItemVariant( CGrenade *pGrenade, CBasePlayerWeapon *pWeapon );
void CSE_ServerShieldPickedUp( CWShield *pShield, CBasePlayer *pPlayer );
void CSE_ServerShieldDropped( CWShield *pShield, CBasePlayer *pPlayer );
