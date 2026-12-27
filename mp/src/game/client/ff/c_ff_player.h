//========= Copyright © 1996-2005, Valve Corporation, All rights reserved. ============//
//
// Purpose:
//
//=============================================================================//

#ifndef C_FF_PLAYER_H
#define C_FF_PLAYER_H
#ifdef _WIN32
#pragma once
#endif

#include "ff_playeranimstate.h"
#include "c_baseplayer.h"
#include "ff_shareddefs.h"
#include "baseparticleentity.h"
#include "ff_esp_shared.h"
#include "ff_mapguide.h"
#include "ff_weapon_base.h"
#include "ff_grenade_base.h"
#include "iviewrender_beams.h"
#include "Sprite.h"
#include "ff_fx_infection.h"
#include "ff_fx_immunity.h"
#include "ff_fx_jetpack.h"
#include "ff_radiotagdata.h"
#include "model_types.h"
#include "IEffects.h"
#include "ff_gamerules.h"

class C_FFBuildableObject;
class C_FFDetpack;
class C_FFDispenser;
class C_FFSentryGun;
class C_FFManCannon;

class CHudGrenade1Timer;
class CHudGrenade2Timer;

#define FF_BUILD_NONE		0
#define FF_BUILD_DISPENSER	1
#define FF_BUILD_SENTRYGUN	2
#define FF_BUILD_DETPACK	3
#define FF_BUILD_MANCANNON	4

// moved this here from ff_shareddefs.h, because it's client-only and needs to stop wasting server compile time
#define FF_CLOAK_MATERIAL "effects/cloak"
#define FF_CLOAK_TEXTURE_GROUP TEXTURE_GROUP_CLIENT_EFFECTS

extern ConVar r_selfshadows;

void SetStealMouseForAimSentry(bool bValue);
bool CanStealMouseForAimSentry(void);

//void SetStealMouseForCloak( bool bValue );
//bool CanStealMouseForCloak( void );

// --> Mirv: More gren priming functions
bool CC_ToggleOne(const CCommand& args = CCommand());
bool CC_ToggleTwo(const CCommand& args = CCommand());
// <-- Mirv: More gren priming functions

bool CC_SpyCloak(const CCommand& args = CCommand());
bool CC_SpySilentCloak(const CCommand& args = CCommand());
bool CC_SpySmartCloak(const CCommand& args = CCommand());

bool CC_EngyMe(const CCommand& args = CCommand());
bool CC_SaveMe(const CCommand& args = CCommand());
bool CC_AmmoMe(const CCommand& args = CCommand());

bool CC_Acknowledge(const CCommand& args = CCommand());
bool CC_Negative(const CCommand& args = CCommand());
bool CC_PassFlag(const CCommand& args = CCommand());
bool CC_TakeFlag(const CCommand& args = CCommand());
bool CC_OnMyWay(const CCommand& args = CCommand());

bool CC_Attacking(const CCommand& args = CCommand());
bool CC_SpottedSentry(const CCommand& args = CCommand());
bool CC_SpottedPipes(const CCommand& args = CCommand());
bool CC_NeedDetpack(const CCommand& args = CCommand());

bool CC_Defending(const CCommand& args = CCommand());
bool CC_Incoming(const CCommand& args = CCommand());
bool CC_SpottedSpy(const CCommand& args = CCommand());
bool CC_NeedSpy(const CCommand& args = CCommand());
bool CC_NeedSentry(const CCommand& args = CCommand());
bool CC_SpottedDetpack(const CCommand& args = CCommand());

// Moved here from ff_shareddefs.h
typedef struct SpyInfo_s
{
	char	m_szName[MAX_PLAYER_NAME_LENGTH];	// Name we're using
	char	m_szNameLastSeen[MAX_PLAYER_NAME_LENGTH];	// Name we're using
	int		m_iTeam;	// Disguised team
	int		m_iClass;	// Disguised class

	void	Set(const char* pszName, int iTeam, int iClass)
	{
		if (pszName[0])
			Q_strcpy(m_szNameLastSeen, pszName);

		Q_strcpy(m_szName, pszName);
		m_iTeam = iTeam;
		m_iClass = iClass;
	}

	void	SetTeam(int iTeam) { m_iTeam = iTeam; }
	void	SetClass(int iClass) { m_iClass = iClass; }
	void	SetName(const char* pszName)
	{
		if (pszName[0])
			Q_strcpy(m_szNameLastSeen, pszName);

		Q_strcpy(m_szName, pszName);
	}

	bool	SameGuy(int iTeam, int iClass) const
	{
		return((m_iTeam == iTeam) && (m_iClass == iClass));
	}

} CrosshairInfo_s;

//=============================================================================
//
// Class CFFPipebombCounter
//
//=============================================================================
//-----------------------------------------------------------------------------
// Purpose: Silly class to encapsulate how many pipes a player has out currently
//-----------------------------------------------------------------------------
class CFFPipebombCounter
{
public:
	CFFPipebombCounter(void)
	{
		m_iPipes = -1;
	}

	void Increment(void)
	{
		m_iPipes = clamp(m_iPipes + 1, 0, FF_MAX_PIPEBOMBS);
	}

	// Call this when the player dies
	void Reset(void)
	{
		m_iPipes = -1;
	}

	// Get the number of pipes out
	int GetPipes(void) const
	{
		return m_iPipes;
	}

private:
	int m_iPipes;
};

class C_FFPlayer : public C_BasePlayer, public IFFPlayerAnimStateHelpers
{
public:
	DECLARE_CLASS(C_FFPlayer, C_BasePlayer);
	DECLARE_CLIENTCLASS();
	DECLARE_PREDICTABLE();
	DECLARE_INTERPOLATION();

	C_FFPlayer();
	~C_FFPlayer();

	static C_FFPlayer* GetLocalFFPlayer();
	static C_FFPlayer* GetLocalFFPlayerOrObserverTarget();
	static C_FFPlayer* GetLocalFFPlayerOrAnyObserverTarget();

	virtual void UpdateClientSideAnimation();
	virtual void PostDataUpdate(DataUpdateType_t updateType);
	virtual void OnPreDataChanged(DataUpdateType_t updateType);
	virtual void OnDataChanged(DataUpdateType_t updateType);
	virtual int  DrawModel(int flags);
	virtual bool IsOverridingViewmodel(void) { return IsCloaked(); };
	virtual int	DrawOverriddenViewmodel(C_BaseViewModel* pViewmodel, int flags) { return pViewmodel ? pViewmodel->DrawOverriddenViewmodel(flags) : 0; }
	virtual const QAngle& GetRenderAngles(void);
	void PlayerUse(void);
	float GetMinFOV() const;
	void UpdateUnderwaterState( void );
	bool Weapon_CanSwitchTo( C_BaseCombatWeapon *pWeapon );

	virtual RenderGroup_t GetRenderGroup();

	void DrawPlayerIcons();

	//--- Added by L0ki ---
	virtual void Simulate();
	//---------------------

	// --> hlstriker: Pushes players out of team entities
	void AvoidPlayers(CUserCmd* pCmd);
	bool IsEntIntersectingBox(C_BaseEntity* pEnt, const Vector& boxMin, const Vector& boxMax);
	C_BaseEntity* FindTeamIntersect(C_Team* pTeam, const Vector& boxMin, const Vector& boxMax);
	// <-- hlstriker

	// client version of CBasePlayer::IsOnLadder
	virtual bool IsOnLadder(void) { return GetMoveType() == MOVETYPE_LADDER; }

protected:
	// For render origin
	Vector	m_vecFeetOrigin;

	// Beg: Added by Mulchman for building objects and such
	CNetworkHandle(C_FFDispenser, m_hDispenser);
	CNetworkHandle(C_FFSentryGun, m_hSentryGun);
	CNetworkHandle(C_FFDetpack, m_hDetpack);
	CNetworkHandle(C_FFManCannon, m_hManCannon);

	// Used for seeing if a player is currently
	// trying to build a detpack, dispenser, or sentry gun
	CNetworkVar(bool, m_bStaticBuilding);
	CNetworkVar(bool, m_bBuilding);
	// Tells us what we are currently trying to build
	CNetworkVar(int, m_iCurBuild);

public:
	bool AnyActiveDispenserSabotages() { return (m_iActiveSabotages & 1); }
	bool AnyActiveSentrySabotages() { return (m_iActiveSabotages & 2); }

	bool IsBuilding(void) const;
	bool IsStaticBuilding(void) const;
	int GetCurrentBuild(void) const;
	C_FFDetpack* GetDetpack(void) const;
	C_FFDispenser* GetDispenser(void) const;
	C_FFSentryGun* GetSentryGun(void) const;
	C_FFManCannon* GetManCannon(void) const;
	C_FFBuildableObject* GetBuildable(int iBuildable) const;
	// End: Added by Mulchman for building objects and such

	// Gets the entity at player's current objective (set by Lua)
	CBaseEntity* GetCurrObjectiveEntity(void) { return dynamic_cast<CBaseEntity*>(m_hObjectiveEntity.Get()); }
	// Gets the origin of player's current objective (set by Lua)
	Vector GetCurrObjectiveOrigin(void) { return m_vecObjectiveOrigin.Get(); }

	bool IsInfected(void) const { return m_bInfected; }
	// Two girls for every boy?
	CSmartPtr< CInfectionEmitter >	m_pInfectionEmitter1;
	CSmartPtr< CInfectionEmitter >	m_pInfectionEmitter2;

	int m_iInfectTick;

	bool IsImmune(void) const { return m_bImmune; }
	CSmartPtr< CImmunityEmitter >	m_pImmunityEmitter1;
	CSmartPtr< CImmunityEmitter >	m_pImmunityEmitter2;

	bool IsJetpacking(void) const { return m_bJetpacking; }
	CSmartPtr< CJetpackEmitter >	m_pJetpackEmitter;
private:
	bool m_bInfected;
	bool m_bImmune;
	int m_iActiveSabotages;
	int m_iSpyDisguising;
	bool m_bJetpacking;
	bool m_bJetpackSFXPlaying;
	// Called by shared code.
		// for HUD ammo pickup history
	int m_iOldPrimary;
	int m_iOldSecondary;
public:

	// IFFPlayerAnimState overrides.
	virtual CFFWeaponBase* FFAnim_GetActiveWeapon();
	virtual bool FFAnim_CanMove();
	virtual CFFPlayer* FFAnim_GetPlayer();
	virtual char const* DamageDecal(int bitsDamageType, int gameMaterial);

	void DoAnimationEvent(PlayerAnimEvent_t event);
	bool ShouldDraw();

	IFFPlayerAnimState* m_PlayerAnimState;

	QAngle	m_angEyeAngles;
	CInterpolatedVar< QAngle >	m_iv_angEyeAngles;

	CNetworkVar(int, m_iShotsFired);	// number of shots fired recently

	EHANDLE	m_hRagdoll;

	CFFWeaponBase* GetActiveFFWeapon() const;

	C_BaseAnimating* BecomeRagdollOnClient(bool bCopyEntity);
	IRagdoll* GetRepresentativeRagdoll() const;

	void FireBullet(
		Vector vecSrc,
		const QAngle& shootAngles,
		float vecSpread,
		float flDamage, 	// |-- Mirv: Float
		int iBulletType,
		CBaseEntity* pevAttacker,
		bool bDoEffects,
		float x,
		float y,
		float flSniperRifleCharge = 0.0f); // added by Mulchman 9/20/2005
	// |-- Mirv: Modified a bit

// --> Mirv: Proper sound effects
	void PlayJumpSound(Vector& vecOrigin, surfacedata_t* psurface, float fvol);
	void PlayFallSound(Vector& vecOrigin, surfacedata_t* psurface, float fvol);
	void PlayStepSound(Vector& vecOrigin, surfacedata_t* psurface, float fvol, bool force);
	void UpdateStepSound( surfacedata_t *psurface, const Vector &vecOrigin, const Vector &vecVelocity );

	virtual void Precache();

	float	m_flJumpTime;
	float	m_flFallTime;
	float	m_flACNoJumpTime;
	// <-- Mirv: Proper sound effects

	// ---> added by billdoor
public:
	CNetworkVar(bool, m_fRandomPC);

	int NeedsArmor(void) const { return GetMaxArmor() - GetArmor(); }
	// ---> end

	// ---> Jiggles: Tracks priming times for hint logic
	int m_iUnprimedGrenCount;

	int m_iUnthrownGrenCount;
	CNetworkVar(bool, m_bLastPrimed);
	// ---> end

	// --> mulch
	int GetHealthPercentage(void) const;
	int GetArmorPercentage(void) const;

	// This is so when we ID a disguised spy we use the same
	// player name until that spy disguises as something else
	SpyInfo_s m_hSpyTracking[MAX_PLAYERS + 1];

	// The current guy you're ID'ing
	// This is mainly for if you want to
	// add %i lookup in messages
	CrosshairInfo_s m_hCrosshairInfo;

	virtual ShadowType_t ShadowCastType(void);

public:
	SpyDisguiseWeapon m_DisguisedWeapons[CLASS_CIVILIAN + 1][MAX_WEAPON_SLOTS];
	void MapDisguisedWeaponSlot(int classId, int spyWeaponSlot, CFFWeaponInfo* disguisedWeaponInfo);

	int GetDisguisedClass(void) const;
	int GetDisguisedTeam(void) const;
	bool IsDisguised(void) const;
	// Client-side only -- the return value is positive while disguising (and it changes every time the disguise command is issued)
	//	However, it DOESN'T match up with the actual class (b/c it needs to change if the same class disguise is picked again)
	int IsDisguising(void) const { return m_iSpyDisguising; }
	CNetworkVar(int, m_iSpyDisguise);

	int GetLastDisguisedClass(void) const;
	int GetLastDisguisedTeam(void) const;
	bool HasLastDisguise(void) const;
	CNetworkVar(int, m_iLastSpyDisguise);

public:
	// Returns true if the player can disguise
	bool IsDisguisable(void) const { return m_bDisguisable; }
private:
	bool m_bDisguisable;
	// <-- mulch

private:
	// ---> FF movecode stuff (billdoor)
//	friend CFFGameMovement;
	void StartSkiing(void) { if (m_iSkiState == 0) m_iSkiState = 1; m_iLocalSkiState = 1; };
	void StopSkiing(void) { if (m_iSkiState == 1) m_iSkiState = 0; m_iLocalSkiState = 0; };
	int GetSkiState(void) { return m_iSkiState.Get(); };
	CNetworkVar(int, m_iSkiState);
	// this version of the ski state is not sent over the network, but is altered only by the movecode for the local player
	int m_iLocalSkiState;
	// ---> end

//private:
	// This isn't velocity.Length() so only use it for cloak stuffs
	//float m_flCloakSpeed;
//public:
	//float GetCloakSpeed( void ) const { return m_flCloakSpeed; }

public:
	float GetMovementSpeed() const;

	// Beg: Added by L0ki for grenade stuff
public:
	CNetworkVar(int, m_iGrenadeState);
	CNetworkVar(int, m_iPrimary);
	CNetworkVar(int, m_iSecondary);
	CNetworkVar(int, m_iPrimedGrenadeColor);
	CNetworkVar(bool, m_bPrimingVisibleDLight);

	CNetworkVar(float, m_flPrimeTime);
	CNetworkVar(bool, m_bWantToThrowGrenade);			// does the client want to throw this grenade as soon as possible?
	// End: Added by L0ki for grenade stuff

	// squeek: If the player has been detected as attempting to mathack
	bool m_bMathackDetected;

	// --> Mirv: Map guide stuff
	CNetworkHandle(CFFMapGuide, m_hNextMapGuide);
	CNetworkHandle(CFFMapGuide, m_hLastMapGuide);

	float		m_flNextMapGuideTime;
	// <-- Mirv: Map guide stuff

	// --> Mirv: Conc stuff
	float m_flConcTime;
	QAngle m_angConced, m_angConcedTest;

	CNetworkVar(float, m_flTrueAimTime);
	CNetworkVar(float, m_flHitTime);

	virtual const QAngle& EyeAngles();
	virtual void CalcViewModelView(const Vector& eyeOrigin, const QAngle& eyeAngles);
	virtual void CalcView(Vector& eyeOrigin, QAngle& eyeAngles, float& zNear, float& zFar, float& fov);

	virtual void ClientThink(void);
	virtual void PreThink(void);
	virtual void PostThink(void);
	// <-- Mirv: Conc stuff

	// --> Mirv: Hold some class info on the player side
	CNetworkVar( int, m_iClassStatus );
	int GetClassSlot(void) const;

	void ClassSpecificSkill();
	void ClassSpecificSkillHold();
	void ClassSpecificSkill_Post();
	// <-- Mirv: Hold some class info on the player side

	CNetworkVar(float, m_flNextClassSpecificSkill);
	CNetworkVar(int, m_iJetpackFuel);
	CNetworkVar(float, m_flJetpackNextFuelRechargeTime);
	CNetworkVar(float, m_flJetpackRefuelProgress);
	CNetworkVar(float, m_flJetpackCooldown);
	CNetworkVar(int, m_iJetpackBurstFuelUsed);
	CNetworkVar(bool, m_bJetpackDepleted);

	int	  m_iSpawnInterpCounter;
	int	  m_iSpawnInterpCounterCache;

	void SwapToWeapon(FFWeaponID);
	void SwapToWeaponSlot(int iSlot);

	bool m_bFirstSpawn;
	virtual void Spawn(void);
	virtual bool CreateMove(float flInputSampleTime, CUserCmd* pCmd);

	virtual void Death();

	// Mirv: In TFC the AbsOrigin is midway up the model. We need to take this into
	// account for various things.
	Vector GetFeetOrigin(void);

	virtual void FireBullets(const FireBulletsInfo_t& info);
	virtual bool HandleShotImpactingWater(const FireBulletsInfo_t& info, const Vector& vecEnd, ITraceFilter* pTraceFilter, Vector* pVecTracerDest);

	virtual void AddEntity();
	void ReleaseFlashlight();
	virtual void NotifyShouldTransmit(ShouldTransmitState_t state);
	virtual bool ShouldReceiveProjectedTextures(int flags);

	Beam_t* m_pFlashlightBeam;

	float		m_flIdleTime;

	bool Weapon_Switch(CBaseCombatWeapon* pWeapon, int viewmodelindex = 0);
	CBaseCombatWeapon* m_pOldActiveWeapon;

	CNetworkVar(float, m_flNextJumpTimeForDouble);
	CNetworkVar(bool, m_bCanDoubleJump);

	virtual		float GetFOV();

	float		m_flSpeedModifier;
	bool m_bAssaultCannonAnchored;
	float m_flAssaultCannonAnchorEndTime;
	float m_flAssaultCannonAnchorDuration;

	int			m_iHallucinationIndex;
	float		m_flHallucinationFinish;

	// Defrag -> Needed to stop flashlight conc-hax!
	void	UpdateFlashlight(void);

	// ----------------------------------
public:
	Color GetTeamColor(void) const { return m_clrTeamColor; }
protected:
	Color m_clrTeamColor;
	// ----------------------------------

	// ----------------------------------
	// SaveMe stuffs
public:
	bool IsInSaveMe(void) const { return m_bSaveMe; }
protected:
	bool m_bSaveMe;
	float m_flSaveMeTime; //Also used for EngyMe and AmmoMe
	// ----------------------------------

	// ----------------------------------
	// EngyMe stuffs
public:
	bool IsInEngyMe(void) const { return m_bEngyMe; }
protected:
	bool m_bEngyMe;
	// ----------------------------------

	// ----------------------------------
	// AmmoMe stuffs
public:
	bool IsInAmmoMe(void) const { return m_bAmmoMe; }
protected:
	bool m_bAmmoMe;
	// ----------------------------------

// ELMO ***
	// ----------------------------------
	// Concussion
public:
	bool IsConcussed(void) const { return m_bConcussed; }
protected:
	bool m_bConcussed;
	// ----------------------------------
// *** ELMO

	// ----------------------------------

// ELMO ***
	// ----------------------------------
	// Concussion
public:
	bool IsTranqed(void) const { return m_bTranqed; }
protected:
	bool m_bTranqed;
	// ----------------------------------
// *** ELMO

// SQUEEK ***
	// ----------------------------------
	// Sliding
public:
	bool IsSliding(void) const { return m_bSliding; }
	float m_flSlidingTime;

protected:
	bool m_bSliding;
	// ----------------------------------
// *** SQUEEK

public:
	bool IsRampsliding(void) const { return m_bIsRampsliding; }
	void SetRampsliding(bool bIsRampsliding) { m_bIsRampsliding = bIsRampsliding; }
protected:
	bool m_bIsRampsliding;
	float m_flNextRampslideFX;

	// is the ramp slide sound playing?
	// added to avoid console spam with sv_soundemitter_trace 1
	// so we only call StopSound() when we actually need to
	bool m_bSlideSFXPlaying;

	// ----------------------------------
	// Cloak stuff
public:
	void Command_SpyCloak(const CCommand& args = CCommand());
	void Command_SpySilentCloak(const CCommand& args = CCommand());
	void Command_SpySmartCloak(const CCommand& args = CCommand());
	void Command_AmmoMe(const CCommand& args = CCommand());
	void Command_SaveMe(const CCommand& args = CCommand());
	void Command_EngyMe(const CCommand& args = CCommand());

	void Command_Acknowledge(const CCommand& args = CCommand());
	void Command_Negative(const CCommand& args = CCommand());
	void Command_PassFlag(const CCommand& args = CCommand());
	void Command_TakeFlag(const CCommand& args = CCommand());
	void Command_Attacking(const CCommand& args = CCommand());
	void Command_SpottedSentry(const CCommand& args = CCommand());
	void Command_SpottedPipes(const CCommand& args = CCommand());
	void Command_NeedDetpack(const CCommand& args = CCommand());
	void Command_OnMyWay(const CCommand& args = CCommand());
	void Command_Defending(const CCommand& args = CCommand());
	void Command_Incoming(const CCommand& args = CCommand());
	void Command_SpottedSpy(const CCommand& args = CCommand());
	void Command_NeedSpy(const CCommand& args = CCommand());
	void Command_NeedSentry(const CCommand& args = CCommand());
	void Command_SpottedDetpack(const CCommand& args = CCommand());

	bool IsGrenade1Primed( void );
	bool IsGrenade2Primed( void );
	bool IsGrenadePrimed( void );
	void ResetGrenadeState( void );

	// --> shared
	void PrimeGrenade1( void ); // prime primary grenade
	void PrimeGrenade2( void ); // prime secondary grenade
	void ThrowPrimedGrenade( void ); // throw currently primed grenade (this is also not ThrowGrenade() because that already exists)
	// <-- shared

	CHudGrenade1Timer *m_pGrenade1Timer;
	CHudGrenade2Timer *m_pGrenade2Timer;

	bool IsCloaked(void) const { return m_iCloaked != 0; }
	bool GuaranteedCloaked(void) const;
private:
	void Cloak(void);
	unsigned int m_iCloaked;
	bool m_bWasCloaked;
	float m_flCloakSecond;
	float m_flNextCloak;

public:
	// Returns true if the player can cloak
	bool IsCloakable(void) const { return m_bCloakable; }
private:
	bool m_bCloakable;
	// ----------------------------------

	// ----------------------------------
	// Overpressure stuff
public:
	void Overpressure(void);
	bool CanJetpack(void);
	void JetpackHold(void);
	void JetpackStop( void );
	void JetpackRechargeThink(void);
	void SharedPreThink(void);
	void GrenadeThink(void);

	CNetworkVar( bool, m_bCanUseJetpack );
	// ----------------------------------

	// ----------------------------------
	// Local slowfield
public:
	C_FFGrenadeBase* GetActiveSlowfield(void) { return m_hActiveSlowfield.Get(); }
	bool IsInSlowfield(void) { return (m_hActiveSlowfield != NULL); }
private:
	CNetworkHandle(C_FFGrenadeBase, m_hActiveSlowfield);
	// ----------------------------------

private:
	C_FFPlayer(const C_FFPlayer&);
	CHandle<C_BaseCombatWeapon>		m_hMyWeapons[MAX_WEAPONS];
	CHandle< C_BaseCombatWeapon > m_hActiveWeapon;

	// ----------------------------------
	// Local radio tag data
public:
	C_FFRadioTagData* GetRadioTagData(void) { return m_hRadioTagData.Get(); }
private:
	CNetworkHandle(C_FFRadioTagData, m_hRadioTagData);
	// ----------------------------------

	// ----------------------------------
	// Pipebomb stuff
public:
	CFFPipebombCounter* GetPipebombCounter(void) { return &m_hPipebombCounter; }
private:
	CFFPipebombCounter m_hPipebombCounter;
	// ----------------------------------

	// ----------------------------------
	// info_intermission angles
private:
	QAngle m_vecInfoIntermission;
	// ----------------------------------

	// Entity at player's current objective (set by Lua)
	CNetworkHandle(CBaseEntity, m_hObjectiveEntity);
	// Location of player's current objective (also set by Lua)
	CNetworkVector(m_vecObjectiveOrigin);

	// Dexter: grenade timer killin' shit
	static void StopGrenTimersListener(bf_read& msg);
	//public:
	//	void C_FFPlayer::GrenadeTimerExpired(C_FFTimer *pTimer);
public:
	CNetworkVar(float, m_flLastSpawnTime);
	float GetNextCloak() { return m_flNextCloak; }
	bool m_bClassicViewModels;
	CNetworkVar(bool, m_bClassicViewModelsParity);
	CNetworkVar(int, m_iHandViewModelMode);
};

// Just straight up copying the server version. Tired
// of this nonsense.
inline C_FFPlayer* ToFFPlayer(CBaseEntity* pEntity)
{
	if (!pEntity || !pEntity->IsPlayer())
		return NULL;

#ifdef _DEBUG
	Assert(dynamic_cast<C_FFPlayer*>(pEntity) != 0);
#endif
	return static_cast<C_FFPlayer*>(pEntity);
}

#endif // C_FF_PLAYER_H
