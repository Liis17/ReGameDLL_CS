#pragma once

#include "../../../../game_shared/cse_protocol.h"

class CBasePlayer;

void CSE_ServerInit( void );
void CSE_ServerReset( void );
void CSE_ServerClientReady( CBasePlayer *pPlayer );
void CSE_ServerUserInfoChanged( CBasePlayer *pPlayer, const char *infoBuffer );
void CSE_ServerRoundResult( int winner, int roundNumber );
void CSE_ServerObjective( int objective, CBasePlayer *pActor );
