#include "precompiled.h"
#include "client.h"
#include "cse_progression.h"
#include "../../../../game_shared/cse_loadout.h"
#include "../../../../game_shared/cse_weapon_catalog.h"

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
		WRITE_SHORT( CSE_FEATURE_OBJECTIVES | CSE_FEATURE_ROUND_RESULTS |
			CSE_FEATURE_ITEM_COSMETICS | CSE_FEATURE_PLAYER_COSMETICS );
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

static void CSE_SendItemVariant( CBasePlayer *pPlayer, int catalogIndex, int encodedVariant, int sequence )
{
	if( !gmsgCseProg || !CSE_ServerClientSupports( pPlayer ) )
		return;

	MESSAGE_BEGIN( MSG_ONE, gmsgCseProg, nullptr, pPlayer->pev );
		WRITE_BYTE( CSE_PROTOCOL_VERSION );
		WRITE_BYTE( CSE_PROG_ITEM_VARIANT );
		WRITE_SHORT( sequence );
		WRITE_BYTE( catalogIndex );
		WRITE_BYTE( encodedVariant );
	MESSAGE_END();
}

static void CSE_SendItemDropped( CBasePlayer *pPlayer, int catalogIndex, int sequence )
{
	if( !gmsgCseProg || !CSE_ServerClientSupports( pPlayer ) )
		return;

	MESSAGE_BEGIN( MSG_ONE, gmsgCseProg, nullptr, pPlayer->pev );
		WRITE_BYTE( CSE_PROTOCOL_VERSION );
		WRITE_BYTE( CSE_PROG_ITEM_DROPPED );
		WRITE_SHORT( sequence );
		WRITE_BYTE( catalogIndex );
	MESSAGE_END();
}

static void CSE_SendPlayerVariant( CBasePlayer *recipient, CBasePlayer *source,
	int catalogIndex, int encodedVariant, int sequence )
{
	if( !gmsgCseProg || !CSE_ServerClientSupports( recipient ) || !source )
		return;

	MESSAGE_BEGIN( MSG_ONE, gmsgCseProg, nullptr, recipient->pev );
		WRITE_BYTE( CSE_PROTOCOL_VERSION );
		WRITE_BYTE( CSE_PROG_PLAYER_VARIANT );
		WRITE_SHORT( sequence );
		WRITE_BYTE( source->entindex() );
		WRITE_BYTE( catalogIndex );
		WRITE_BYTE( encodedVariant );
	MESSAGE_END();
}

static int CSE_ServerLoadoutVariant( CBasePlayer *pPlayer, int catalogIndex )
{
	if( !pPlayer || catalogIndex < 0 || catalogIndex >= CSE_WEAPON_CATALOG_COUNT )
		return 0;

	char *infoBuffer = GET_INFO_BUFFER( pPlayer->edict() );
	const char *encoded = infoBuffer ? GET_KEY_VALUE( infoBuffer, "cse_loadout" ) : nullptr;
	CSELoadout loadout;
	if( !CSE_LoadoutDecode( encoded, loadout ) )
		return 0;

	int variant = loadout.variant[catalogIndex];
	return variant >= 0 && variant <= 4 ? variant : 0;
}

static int CSE_ServerEnsureItemVariant( CBasePlayerItem *pItem, CBasePlayer *pPlayer )
{
	if( !pItem )
		return 0;

	int catalogIndex = CSE_WeaponCatalogIndexForEngineId( pItem->m_iId );
	if( catalogIndex < 0 )
		return 0;

	int encodedVariant = pItem->pev->iuser4;
	if( encodedVariant < 1 || encodedVariant > 255 )
	{
		encodedVariant = CSE_ServerLoadoutVariant( pPlayer, catalogIndex ) + 1;
		pItem->pev->iuser4 = encodedVariant;
	}
	return encodedVariant;
}

static bool CSE_ServerIsShieldPlayerModel( const char *playerModel )
{
	static const char prefix[] = "models/shield/p_shield_";
	return playerModel && !Q_strnicmp( playerModel, prefix, sizeof( prefix ) - 1 );
}

static int CSE_ServerPlayerCatalogIndex( CBasePlayerWeapon *pWeapon, const char *playerModel )
{
	if( CSE_ServerIsShieldPlayerModel( playerModel ) )
		return CSE_WEAPON_SHIELD;
	return pWeapon ? CSE_WeaponCatalogIndexForEngineId( pWeapon->m_iId ) : -1;
}

static int CSE_ServerPlayerVariantForCatalog( CBasePlayerWeapon *pWeapon, CBasePlayer *pPlayer, int catalogIndex )
{
	if( catalogIndex == CSE_WEAPON_SHIELD )
		return CSE_ServerLoadoutVariant( pPlayer, catalogIndex ) + 1;
	return CSE_ServerEnsureItemVariant( pWeapon, pPlayer );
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
	if( !CSE_ServerClientSupports( pPlayer ) )
		return;

	for( int i = 1; i <= gpGlobals->maxClients; i++ )
	{
		CBasePlayer *source = UTIL_PlayerByIndex( i );
		if( !source || !source->IsPlayer() || !source->m_pActiveItem )
			continue;

		CBasePlayerWeapon *weapon = static_cast<CBasePlayerWeapon *>( source->m_pActiveItem->GetWeaponPtr() );
		if( !weapon )
			continue;
		const char *playerModel = source->pev->weaponmodel ? STRING( source->pev->weaponmodel ) : nullptr;
		int catalogIndex = CSE_ServerPlayerCatalogIndex( weapon, playerModel );
		if( catalogIndex < 0 )
			continue;
		int encodedVariant = CSE_ServerPlayerVariantForCatalog( weapon, source, catalogIndex );
		CSE_SendPlayerVariant( pPlayer, source, catalogIndex, encodedVariant, CSE_NextSequence() );
	}
}

void CSE_ServerUserInfoChanged( CBasePlayer *pPlayer, const char *infoBuffer )
{
	if( CSE_ServerClientSupports( pPlayer, infoBuffer ) )
	{
		CSE_SendHello( pPlayer, infoBuffer );
		if( pPlayer->m_pActiveItem )
		{
			CBasePlayerWeapon *weapon = static_cast<CBasePlayerWeapon *>( pPlayer->m_pActiveItem->GetWeaponPtr() );
			const char *playerModel = pPlayer->pev->weaponmodel ? STRING( pPlayer->pev->weaponmodel ) : nullptr;
			CSE_ServerPlayerVariant( weapon, playerModel );
		}
	}
}

void CSE_ServerItemPickedUp( CBasePlayerItem *pItem, CBasePlayer *pPlayer )
{
	if( !pItem || !pPlayer )
		return;

	int catalogIndex = CSE_WeaponCatalogIndexForEngineId( pItem->m_iId );
	if( catalogIndex < 0 )
		return;

	int encodedVariant = CSE_ServerEnsureItemVariant( pItem, pPlayer );
	CSE_SendItemVariant( pPlayer, catalogIndex, encodedVariant, CSE_NextSequence() );
}

void CSE_ServerItemDropped( CBasePlayerItem *pItem )
{
	if( !pItem || !pItem->m_pPlayer )
		return;

	int catalogIndex = CSE_WeaponCatalogIndexForEngineId( pItem->m_iId );
	if( catalogIndex >= 0 )
		CSE_SendItemDropped( pItem->m_pPlayer, catalogIndex, CSE_NextSequence() );
}

void CSE_ServerPlayerVariant( CBasePlayerWeapon *pWeapon, const char *playerModel )
{
	if( !pWeapon || !pWeapon->m_pPlayer )
		return;

	if( !playerModel && pWeapon->m_pPlayer->pev->weaponmodel )
		playerModel = STRING( pWeapon->m_pPlayer->pev->weaponmodel );
	int catalogIndex = CSE_ServerPlayerCatalogIndex( pWeapon, playerModel );
	if( catalogIndex < 0 )
		return;

	int encodedVariant = CSE_ServerPlayerVariantForCatalog( pWeapon, pWeapon->m_pPlayer, catalogIndex );
	for( int i = 1; i <= gpGlobals->maxClients; i++ )
	{
		CBasePlayer *recipient = UTIL_PlayerByIndex( i );
		if( recipient && recipient->IsPlayer() )
			CSE_SendPlayerVariant( recipient, pWeapon->m_pPlayer, catalogIndex, encodedVariant, CSE_NextSequence() );
	}
}

void CSE_ServerTransferItemVariant( CGrenade *pGrenade, CBasePlayerWeapon *pWeapon )
{
	if( !pGrenade || !pWeapon )
		return;

	int encodedVariant = CSE_ServerEnsureItemVariant( pWeapon, pWeapon->m_pPlayer );
	if( encodedVariant > 0 )
		pGrenade->pev->iuser4 = encodedVariant;
}

void CSE_ServerShieldPickedUp( CWShield *pShield, CBasePlayer *pPlayer )
{
	if( !pShield || !pPlayer )
		return;

	int encodedVariant = pShield->pev->iuser4;
	if( encodedVariant < 1 || encodedVariant > 255 )
	{
		encodedVariant = CSE_ServerLoadoutVariant( pPlayer, CSE_WEAPON_SHIELD ) + 1;
		pShield->pev->iuser4 = encodedVariant;
	}
	CSE_SendItemVariant( pPlayer, CSE_WEAPON_SHIELD, encodedVariant, CSE_NextSequence() );
}

void CSE_ServerShieldDropped( CWShield *pShield, CBasePlayer *pPlayer )
{
	if( !pShield || !pPlayer )
		return;

	if( pShield->pev->iuser4 < 1 || pShield->pev->iuser4 > 255 )
		pShield->pev->iuser4 = CSE_ServerLoadoutVariant( pPlayer, CSE_WEAPON_SHIELD ) + 1;
	CSE_SendItemDropped( pPlayer, CSE_WEAPON_SHIELD, CSE_NextSequence() );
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
