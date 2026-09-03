#include "precompiled.h"
#include "client.h"
#include "cse_progression.h"

static int g_CSEServerSequence;

static bool CSE_ServerClientSupports( CBasePlayer *pPlayer, const char *infoBuffer = nullptr )
{
	if( !pPlayer || !pPlayer->IsPlayer() )
		return false;

	const char *buffer = infoBuffer ? infoBuffer : GET_INFO_BUFFER( pPlayer->edict() );
	if( !buffer )
		return false;

	const char *protocol = GET_KEY_VALUE( (char *)buffer, "cse_proto" );
	return protocol && atoi( protocol ) >= CSE_PROTOCOL_VERSION;
}

static int CSE_NextSequence( void )
{
	if( ++g_CSEServerSequence > 32767 )
		g_CSEServerSequence = 1;
	return g_CSEServerSequence;
}

static void CSE_SendHello( CBasePlayer *pPlayer, const char *infoBuffer = nullptr )
{
	if( !gmsgCseProg || !CSE_ServerClientSupports( pPlayer, infoBuffer ) )
		return;

	MESSAGE_BEGIN( MSG_ONE, gmsgCseProg, nullptr, pPlayer->pev );
		WRITE_BYTE( CSE_PROTOCOL_VERSION );
		WRITE_BYTE( CSE_PROG_HELLO );
		WRITE_SHORT( 0 );
		WRITE_SHORT( CSE_FEATURE_OBJECTIVES | CSE_FEATURE_ROUND_RESULTS );
	MESSAGE_END();
}

static void CSE_SendRoundResult( CBasePlayer *pPlayer, int winner, int roundNumber, int sequence )
{
	MESSAGE_BEGIN( MSG_ONE, gmsgCseProg, nullptr, pPlayer->pev );
		WRITE_BYTE( CSE_PROTOCOL_VERSION );
		WRITE_BYTE( CSE_PROG_ROUND_RESULT );
		WRITE_SHORT( sequence );
		WRITE_BYTE( winner );
		WRITE_SHORT( (short)roundNumber );
	MESSAGE_END();
}

static void CSE_SendObjective( CBasePlayer *pPlayer, int objective, int sequence )
{
	MESSAGE_BEGIN( MSG_ONE, gmsgCseProg, nullptr, pPlayer->pev );
		WRITE_BYTE( CSE_PROTOCOL_VERSION );
		WRITE_BYTE( CSE_PROG_OBJECTIVE );
		WRITE_SHORT( sequence );
		WRITE_BYTE( objective );
	MESSAGE_END();
}

void CSE_ServerInit( void )
{
	g_CSEServerSequence = 0;
}

void CSE_ServerReset( void )
{
	g_CSEServerSequence = 0;
}

void CSE_ServerClientReady( CBasePlayer *pPlayer )
{
	CSE_SendHello( pPlayer );
}

void CSE_ServerUserInfoChanged( CBasePlayer *pPlayer, const char *infoBuffer )
{
	if( CSE_ServerClientSupports( pPlayer, infoBuffer ) )
		CSE_SendHello( pPlayer, infoBuffer );
}

void CSE_ServerRoundResult( int winner, int roundNumber )
{
	if( winner != CSE_ROUND_DRAW && winner != CSE_ROUND_TERRORISTS && winner != CSE_ROUND_CT )
		return;
	if( !gmsgCseProg )
		return;

	int sequence = CSE_NextSequence();
	for( int i = 1; i <= gpGlobals->maxClients; i++ )
	{
		CBasePlayer *pPlayer = UTIL_PlayerByIndex( i );
		if( !CSE_ServerClientSupports( pPlayer ) )
			continue;
		CSE_SendRoundResult( pPlayer, winner, roundNumber, sequence );
	}
}

void CSE_ServerObjective( int objective, CBasePlayer *pActor )
{
	if( objective < CSE_OBJECTIVE_BOMB_PLANT || objective > CSE_OBJECTIVE_TERRORIST_ESCAPE )
		return;
	if( !gmsgCseProg || !CSE_ServerClientSupports( pActor ) )
		return;

	CSE_SendObjective( pActor, objective, CSE_NextSequence() );
}
