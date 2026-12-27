//========= Copyright © 1996-2005, Valve Corporation, All rights reserved. ============//
//
// Purpose: The TF Game rules object
//
// $Workfile:     $
// $Date: 2005/08/26 22:00:12 $
// $NoKeywords: $
//=============================================================================//

#ifndef FF_GAMERULES_H
#define FF_GAMERULES_H

#ifdef _WIN32
#pragma once
#endif


#include "teamplay_gamerules.h"
#include "convar.h"
#include "gamevars_shared.h"

#ifdef CLIENT_DLL
	#include "c_baseplayer.h"
#else
	#include "player.h"
	#include "ff_mapfilter.h"
#endif

#include "ff_buildableobject.h"
#include "ff_buildable_sentrygun.h"
#include "ff_buildable_detpack.h"
#include "ff_buildable_mancannon.h"
#include "ff_buildable_dispenser.h"


#ifdef CLIENT_DLL
	#define CFFGameRules C_FFGameRules
	#define CFFGameRulesProxy C_FFGameRulesProxy
#endif

#ifdef GAME_DLL
	extern ConVar mp_respawndelay;	
#endif

class CFFGameRulesProxy : public CGameRulesProxy
{
public:
	DECLARE_CLASS( CFFGameRulesProxy, CGameRulesProxy );
	DECLARE_NETWORKCLASS();
};

#ifdef GAME_DLL
// Reset flags. Keep the order the same
// as in base.lua!
enum ApplyToFlag_e
{
	AT_KILL_PLAYERS = 0,
	AT_RESPAWN_PLAYERS,
	AT_DROP_ITEMS,
	AT_FORCE_DROP_ITEMS,
	AT_THROW_ITEMS,
	AT_FORCE_THROW_ITEMS,
	AT_RETURN_CARRIED_ITEMS,
	AT_RETURN_DROPPED_ITEMS,
	AT_REMOVE_RAGDOLLS,
	AT_REMOVE_PACKS,
	AT_REMOVE_PROJECTILES,
	AT_REMOVE_BUILDABLES,
	AT_REMOVE_DECALS,
	AT_END_MAP,
	AT_RELOAD_CLIPS,
	AT_ALLOW_RESPAWN,
	AT_DISALLOW_RESPAWN,

	// Change class "ApplyTo" flags
	AT_CHANGECLASS_SCOUT,
	AT_CHANGECLASS_SNIPER,
	AT_CHANGECLASS_SOLDIER,
	AT_CHANGECLASS_DEMOMAN,
	AT_CHANGECLASS_MEDIC,
	AT_CHANGECLASS_HWGUY,
	AT_CHANGECLASS_PYRO,
	AT_CHANGECLASS_SPY,
	AT_CHANGECLASS_ENGINEER,
	AT_CHANGECLASS_CIVILIAN,
	AT_CHANGECLASS_RANDOM,

	// Change team "ApplyTo" flags
	AT_CHANGETEAM_BLUE,
	AT_CHANGETEAM_RED,
	AT_CHANGETEAM_YELLOW,
	AT_CHANGETEAM_GREEN,
	AT_CHANGETEAM_SPEC,

	AT_STOP_PRIMED_GRENS,

	// Yeah
	AT_MAX_FLAG
};
#endif

class CFFGameRules : public CTeamplayRules
{
public:
	DECLARE_CLASS( CFFGameRules, CTeamplayRules );

	virtual bool	ShouldCollide( int collisionGroup0, int collisionGroup1 );
	bool ShouldCollideForTrace( int traceCollisionGroup, int targetCollisionGroup );

	virtual int		PlayerRelationship(CBaseEntity *pPlayer, CBaseEntity *pTarget);

	// Get the view vectors for this mod.
	const CViewVectors *GetViewVectors() const;

	// Changed to incorporate buildables and to stop the fugly casting. 
	// Previously, with FCanPlayerTakeDamage(), everything had to be cast down. 
	// You can now pass players, sentries & dispensers to the function.  
	bool	FCanTakeDamage( CBaseEntity *pVictim, CBaseEntity *pAttacker);
	bool	FCanTakeDamage( CBaseEntity *pVictim, CBaseEntity *pAttacker, const CTakeDamageInfo &info ) {return TRUE;};	// can this player take damage from this attacker?

	// Modified by L0ki: we dont drop weapons, but do drop all ammo types, in FF
	int DeadPlayerAmmo( CBasePlayer *pPlayer ) { return GR_PLR_DROP_AMMO_ALL; }
	int DeadPlayerWeapons( CBasePlayer *pPlayer ) { return GR_PLR_DROP_GUN_NO; }

	bool FAllowNPCs( void ) { return false; } // Jiggles: No need for NPCs in FF :)

	virtual bool	IsTeamplay( void ) { return false;	}
	bool			IsIntermission();

	// Returns whether or not iTeam1 is allied to iTeam2
	int				IsTeam1AlliedToTeam2( int iTeam1, int iTeam2 );

	void			PlayerKilled(CBasePlayer *pVictim, const CTakeDamageInfo &info);

	// display game description on discord rich presence
	const char*		GetGameDescription(void);

#ifdef CLIENT_DLL

	DECLARE_CLIENTCLASS_NOBASE(); // This makes datatables able to access our private vars.

	CFFGameRules( void ) { m_flRoundStarted = 0.0f; }

#else

	DECLARE_SERVERCLASS_NOBASE(); // This makes datatables able to access our private vars.
	
	CFFGameRules();
	virtual ~CFFGameRules();

	virtual void	RadiusDamage(const CTakeDamageInfo &info, const Vector &vecSrc, float flRadius, int iClassIgnore, CBaseEntity *pEntityIgnore);
	virtual float	GetAdjustedPushForce(float flPushForce, CBaseEntity *pVictim, const CTakeDamageInfo &info);
	virtual float	GetAdjustedDamage(float flDamage, CBaseEntity *pVictim, const CTakeDamageInfo &info);

	void DeathNotice( CBasePlayer *pVictim, const CTakeDamageInfo &info );

	virtual float	FlPlayerFallDamage(CBasePlayer *pPlayer);
	virtual bool	FlPlayerFallDeathDoesScreenFade( CBasePlayer *pPlayer );
	virtual bool	ClientCommand( CBaseEntity *pEdict, const CCommand& args );
	virtual void	Think();
	virtual void	BuildableKilled( CFFBuildableObject *pObject, const CTakeDamageInfo& info );

	virtual const char *GetChatPrefix( bool bTeamOnly, CBasePlayer *pPlayer );
	virtual const char *GetChatLocation( bool bTeamOnly, CBasePlayer *pPlayer );

	virtual void	Precache();

	// This resets the map currently in progress
	virtual void	RestartRound( void );

	virtual void	ResetUsingCriteria( bool *pbFlags, int iTeam = TEAM_UNASSIGNED, CFFPlayer *pFFPlayer = NULL, bool bFullReset = false );
	virtual void	GoToIntermission( void );

	virtual void	UpdateSpawnPoints();
	CUtlVector<CBaseEntity*> m_SpawnPoints;

	// for moving the spawn spot around the original spawn spot if other players are inside it
	virtual Vector GetPlayerSpawnSpotOffset( const CBasePlayer *pPlayer, const Vector vecOrigin, const Vector vecPlayerBoundsMins, const Vector vecPlayerBoundsMaxs );
	CBaseEntity *GetPlayerSpawnSpot( CBasePlayer *pPlayer );

	virtual bool	IsSpawnPointClear( CBaseEntity *pSpot, CBasePlayer *pPlayer );
	virtual bool	IsSpawnPointValid( CBaseEntity *pSpot, CBasePlayer *pPlayer );
	virtual bool	FPlayerCanRespawn( CBasePlayer *pPlayer );
	virtual bool	ClientConnected( edict_t *pEdict, const char *pszName, const char *pszAddress, char *reject, int maxrejectlen );
	virtual void	ClientDisconnected( edict_t *pClient );
	virtual void	LevelShutdown( void );
	
	virtual void	CreateStandardEntities();
	
	virtual void	ClientSettingsChanged( CBasePlayer *pPlayer );

	// display game description on discord rich presence
	// clients should not be able to use this, obviously
	virtual void	SetGameDescription(const char* szGameDescription);

//private:
//	CFFMapFilter	m_hMapFilter;

#endif

protected:

	// Prematch stuff
	float	m_flGameStarted;
	float	m_flNextMsg;
	CNetworkVar( float, m_flRoundStarted );

private:
	// display game description on discord rich presence
	CNetworkString(m_szGameDescription, 32);

public:
	void StartGame(bool bAllowReset=true);
	bool HasGameStarted() { return !( m_flGameStarted < 0 ); }
	float GetRoundStart( void ) const { return m_flRoundStarted; }
	void SetRoundStart( float flStartTime ) { m_flRoundStarted = flStartTime; }

	virtual bool IsConnectedUserInfoChangeAllowed(CBasePlayer* pPlayer);

	virtual const char* GetChatFormat(bool bTeamOnly, CBasePlayer* pPlayer);
};

//-----------------------------------------------------------------------------
// Gets us at the team fortress game rules
//-----------------------------------------------------------------------------

inline CFFGameRules* FFGameRules()
{
	return static_cast<CFFGameRules*>(g_pGameRules);
}

#endif // FF_GAMERULES_H
