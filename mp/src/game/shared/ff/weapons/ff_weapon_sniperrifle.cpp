/// =============== Fortress Forever ==============
/// ======== A modification for Half-Life 2 =======
///
/// @file ff_weapon_sniperrifle.cpp
/// @author Gavin "Mirvin_Monkey" Bramhill
/// @date December 21, 2004
/// @brief The FF sniperrifle code.
///
/// REVISIONS
/// ---------
/// Jan 24, 2005 Mirv: First implementation

#include "cbase.h"
#include "ff_weapon_sniperrifle.h"

static int g_iBeam, g_iHalo;

#ifdef CLIENT_DLL
	ConVar laser_beam_angle("ffdev_laserbeamangle", "0.01", FCVAR_FF_FFDEV_CLIENT);
#endif

//ConVar sniperrifle_chargetime( "ffdev_sniperrifle_chargetime", "5.0", FCVAR_FF_FFDEV_REPLICATED, "Max charge time on Sniper Rifle" );
// chargetime in ff_shareddefs.h
//ConVar sniperrifle_laserdot_scale("ffdev_sniperrifle_laserdot_scale", "0.15", FCVAR_FF_FFDEV_REPLICATED, "Scale of the sniper rifle laser dot");
#define SNIPERRIFLE_LASERDOT_SCALE 0.2f
//ConVar sniperrifle_zoomfov("ffdev_sniperrifle_zoomfov", "25", FCVAR_FF_FFDEV_REPLICATED, "fov of the sniper zoom (+attack2). smaller value = more zoomed in.");
#define SNIPERRIFLE_ZOOMFOV 25

#define SNIPERRIFLE_CHARGE_START	"SniperRifle.charge_start"
#define SNIPERRIFLE_CHARGE_LOOP	"SniperRifle.charge_loop"
#define SNIPERRIFLE_CHARGE_LOOP_LENGTH	4.8936f

//=============================================================================
// CFFWeaponLaserDot
//=============================================================================

//=============================================================================
// CFFWeaponLaserDot tables
//=============================================================================

IMPLEMENT_NETWORKCLASS_ALIASED(FFWeaponLaserDot, DT_FFWeaponLaserDot) 

BEGIN_NETWORK_TABLE(CFFWeaponLaserDot, DT_FFWeaponLaserDot) 
#ifdef CLIENT_DLL
	RecvPropFloat(RECVINFO(m_flStartTime)),
	RecvPropVector(RECVINFO(m_vecBeamStart)),
#else
	SendPropFloat(SENDINFO(m_flStartTime)),
	SendPropVector(SENDINFO(m_vecBeamStart), -1, SPROP_COORD),
#endif
END_NETWORK_TABLE() 

LINK_ENTITY_TO_CLASS(env_fflaserdot, CFFWeaponLaserDot);

BEGIN_DATADESC(CFFWeaponLaserDot) 
	DEFINE_FIELD(m_bIsOn, 				FIELD_BOOLEAN), 
END_DATADESC() 

//=============================================================================
// CFFWeaponLaserDot implementation
//=============================================================================

//-----------------------------------------------------------------------------
// Purpose: Create a laser dot
// Input  : &origin - 
// Output : CFFWeaponLaserDot
//-----------------------------------------------------------------------------
CFFWeaponLaserDot *CFFWeaponLaserDot::Create(const Vector &origin, CBaseEntity *pOwner) 
{
#ifdef GAME_DLL
	CFFWeaponLaserDot *pLaserDot = (CFFWeaponLaserDot *) CBaseEntity::Create("env_fflaserdot", origin, QAngle(0, 0, 0));

	if (pLaserDot == NULL) 
		return NULL;

	pLaserDot->SetRenderMode((RenderMode_t) 9);

	pLaserDot->SetMoveType(MOVETYPE_NONE);
	pLaserDot->AddSolidFlags(FSOLID_NOT_SOLID);
	pLaserDot->AddEffects(EF_NOSHADOW);
	//UTIL_SetSize(pLaserDot, -Vector(4, 4, 4), Vector(4, 4, 4));
	UTIL_SetSize(pLaserDot, vec3_origin, vec3_origin);

	pLaserDot->SetOwnerEntity(pOwner);

	pLaserDot->AddEFlags(EFL_FORCE_CHECK_TRANSMIT);

	pLaserDot->SpriteInit(SNIPER_DOT, origin);
	pLaserDot->SetName(AllocPooledString("TEST"));
	pLaserDot->SetTransparency(kRenderWorldGlow, 255, 255, 255, 255, kRenderFxNoDissipation);
	pLaserDot->SetScale(SNIPERRIFLE_LASERDOT_SCALE);
	pLaserDot->SetOwnerEntity(pOwner);
//	pLaserDot->SetContextThink(LaserThink, gpGlobals->curtime + 0.1f, g_pLaserDotThink);
	pLaserDot->SetSimulatedEveryTick(true);


	return pLaserDot;
#else
	return NULL;
#endif
}

//-----------------------------------------------------------------------------
// Purpose: Need to recompute the collision bounds to include the player too
//			so that the laser dot is active on the client at the right times
//-----------------------------------------------------------------------------
void CFFWeaponLaserDot::SetLaserPosition(const Vector &origin) 
{
	SetAbsOrigin(origin);

	CFFPlayer *pOwner = ToFFPlayer(GetOwnerEntity());

	Vector vecAbsStart = GetAbsOrigin();
	Vector vecAbsEnd = pOwner->Weapon_ShootPosition();
	m_vecBeamStart = vecAbsEnd;

	Vector vecBeamMin, vecBeamMax;
	VectorMin(vecAbsStart, vecAbsEnd, vecBeamMin);
	VectorMax(vecAbsStart, vecAbsEnd, vecBeamMax);

	SetCollisionBounds(vecBeamMin - GetAbsOrigin(), vecBeamMax - GetAbsOrigin());
}

#ifdef CLIENT_DLL

	//-----------------------------------------------------------------------------
	// Purpose: Constructor, get the right materials
	//-----------------------------------------------------------------------------
	CFFWeaponLaserDot::CFFWeaponLaserDot()
	{
		m_pMaterial = materials->FindMaterial("effects/blueblacklargebeam", TEXTURE_GROUP_CLIENT_EFFECTS);
		m_pMaterial->IncrementReferenceCount();
	}

	//-----------------------------------------------------------------------------
	// Purpose: Need to make sure that the render bounds include the source
	//			player too
	//-----------------------------------------------------------------------------
	void CFFWeaponLaserDot::GetRenderBounds(Vector& mins, Vector& maxs)
	{
		// Hey, this is throwing a C_FFPlayer::ToFFPlayer( NULL ) assert... 
		/* CFFPlayer *pOwner = ToFFPlayer(GetOwnerEntity());

		if (!pOwner)
		{
			BaseClass::GetRenderBounds(mins, maxs);
			return;
		} */

		Vector vecAbsStart = GetAbsOrigin();
		// Vector vecAbsEnd = pOwner->Weapon_ShootPosition();
		Vector vecAbsEnd = m_vecBeamStart;

		for (int i = 0; i < 3; ++i)
		{
			if (vecAbsStart[i] < vecAbsEnd[i])
			{
				mins[i] = vecAbsStart[i];
				maxs[i] = vecAbsEnd[i];
			}
			else
			{
				mins[i] = vecAbsEnd[i];
				maxs[i] = vecAbsStart[i];
			}
		}

		Vector vecAbsOrigin = GetAbsOrigin();
		mins -= vecAbsOrigin;
		maxs -= vecAbsOrigin;
		mins -= Vector(32, 32, 32);
		maxs += Vector(32, 32, 32);
	}

	//-----------------------------------------------------------------------------
	// Purpose: Draw our sprite
	//-----------------------------------------------------------------------------
	int CFFWeaponLaserDot::DrawModel(int flags) 
	{
		//See if we should draw
		if (!IsVisible() || (m_bReadyToDraw == false)) 
			return 0;

		//Must be a sprite
		if (modelinfo->GetModelType(GetModel()) != mod_sprite) 
		{
			assert(0);
			return 0;
		}

		float renderscale;
		Vector vecAttachment, vecDir, endPos;
		bool fDrawDot = true;

		int alpha = clamp(150 + 21 * (gpGlobals->curtime - m_flStartTime), 0, 255);

		CFFPlayer *pOwner = ToFFPlayer(GetOwnerEntity());

		// We're going to predict it using the players' angles
		if (pOwner != NULL && pOwner->IsDormant() == false) 
		{
			// Take the eye position and direction
			vecAttachment = pOwner->Weapon_ShootPosition();
			AngleVectors(pOwner->EyeAngles(), &vecDir);

			trace_t tr;
			UTIL_TraceLine(vecAttachment, vecAttachment + (vecDir * MAX_TRACE_LENGTH), MASK_SHOT, pOwner, COLLISION_GROUP_LASER, &tr);

			// Backup without using the normal (for trackerid: #0000866)
			endPos = tr.endpos - vecDir;

			// Bug #0000376: Sniper dot is drawn on sky brushes
			if (tr.surface.flags & SURF_SKY)
				fDrawDot = false;

			// Okay so beams. yes.
			if (!pOwner->IsLocalPlayer()) 
			{
/*				Vector v1 = tr.endpos - tr.startpos;
				Vector v2 = C_BasePlayer::GetLocalPlayer()->EyePosition() - tr.startpos;

#if 1
				v1.NormalizeInPlace();
				v2.NormalizeInPlace();

				float flDot = v1.Dot(v2);
				float flDotBounds = cos(laser_beam_angle.GetFloat());

				if (flDot < 0.0f)
					flDot *= -1.0f;

				if (flDot > flDotBounds)
				{
					float flVisibility = (flDot - flDotBounds) / (1.0f - flDotBounds);
					color32 colour = { 255, 0, 0, alpha * flVisibility };

					FX_DrawLine(tr.startpos, tr.endpos, flVisibility, m_pMaterial, colour);
				}

#else
				Vector vecCross = v1.Cross(v2);

				// Area of parallelogram
				float flLength = vecCross.Length();
				flLength /= v1.Length();

#define MAX_DIST	60.0f

				if (flLength < MAX_DIST)
				{
					float flVisibility = (MAX_DIST - flLength) / MAX_DIST;
					color32 colour = { 255, 0, 0, alpha * flVisibility };

					FX_DrawLine(tr.startpos, tr.endpos, flVisibility, m_pMaterial, colour);
				} */

				Vector vecBeamStart = tr.startpos;
				Vector vecMuzzle;
				QAngle angMuzzle;
				C_BaseCombatWeapon *pWeapon = pOwner->GetActiveWeapon();
				if (pWeapon && pWeapon->GetAttachment(1, vecMuzzle, angMuzzle))
				vecBeamStart = vecMuzzle;
				
				float flWidth = max(1.0f, CalcDistanceToLineSegment (CurrentViewOrigin(), vecBeamStart, tr.endpos) * 0.002f);
				color32 colour = {255, 0, 0, alpha};

				FX_DrawLine(vecBeamStart, tr.endpos, flWidth, m_pMaterial, colour);
			}
		}
		else
		{
			// Just use our position if we can't predict it otherwise
			endPos = GetAbsOrigin();

			float flWidth = max(1.0f, CalcDistanceToLineSegment(CurrentViewOrigin(), m_vecBeamStart, endPos) * 0.002f);
			color32 colour = {255, 0, 0, alpha};

			FX_DrawLine(m_vecBeamStart, endPos, flWidth, m_pMaterial, colour);
		}

		// Randomly flutter
		//renderscale = 16.0f + random->RandomFloat(-2.0f, 2.0f);	
		renderscale = SNIPERRIFLE_LASERDOT_SCALE + random->RandomFloat(-0.005f, 0.005f);

		if (!fDrawDot)
			return 0;

		//Draw it
		int drawn = DrawSprite(
			this, 
			GetModel(), 
			endPos, 
			GetAbsAngles(), 
			m_flFrame, 				// sprite frame to render
			m_hAttachedToEntity, 	// attach to
			m_nAttachment, 			// attachment point
			GetRenderMode(), 		// rendermode
			m_nRenderFX, 
			alpha, 		// alpha
			m_clrRender->r, 
			m_clrRender->g, 
			m_clrRender->b, 
			renderscale);			// sprite scale

		return drawn;
	}

	//-----------------------------------------------------------------------------
	// Purpose: Setup our sprite reference
	//-----------------------------------------------------------------------------
	void CFFWeaponLaserDot::OnDataChanged(DataUpdateType_t updateType) 
	{
		BaseClass::OnDataChanged( updateType );

		if (updateType == DATA_UPDATE_CREATED) 
		{
			SetNextClientThink( CLIENT_THINK_ALWAYS );
		}
	}
#endif

//=============================================================================
// CFFWeaponSniperRifle
//=============================================================================

//=============================================================================
// CFFWeaponSniperRifle tables
//=============================================================================

IMPLEMENT_NETWORKCLASS_ALIASED(FFWeaponSniperRifle, DT_FFWeaponSniperRifle) 

BEGIN_NETWORK_TABLE(CFFWeaponSniperRifle, DT_FFWeaponSniperRifle) 
#ifdef CLIENT_DLL
	RecvPropTime(RECVINFO(m_flFireStartTime)),
	RecvPropBool(RECVINFO(m_bInFire)),
#else
	SendPropTime(SENDINFO(m_flFireStartTime)),
	SendPropBool(SENDINFO(m_bInFire)),
#endif
END_NETWORK_TABLE() 

BEGIN_PREDICTION_DATA(CFFWeaponSniperRifle) 
#ifdef CLIENT_DLL
	DEFINE_PRED_FIELD(m_flFireStartTime, FIELD_FLOAT, FTYPEDESC_INSENDTABLE),
	DEFINE_PRED_FIELD(m_bInFire, FIELD_BOOLEAN, FTYPEDESC_INSENDTABLE),
#endif
END_PREDICTION_DATA() 

LINK_ENTITY_TO_CLASS(ff_weapon_sniperrifle, CFFWeaponSniperRifle);
PRECACHE_WEAPON_REGISTER(ff_weapon_sniperrifle);

//=============================================================================
// CFFWeaponSniperRifle implementation
//=============================================================================

CFFWeaponSniperRifle::CFFWeaponSniperRifle() 
{
	m_bZoomed = false;
	m_bInFire = false;
	m_flFireStartTime = 0.0f;

#ifdef GAME_DLL
	m_bChargeLoopPlaying = false;
	m_flNextChargeLoopTime = 0.0f;
#endif

#ifdef CLIENT_DLL
	m_flNextZoomTime = m_flZoomTime = 0;
	m_iUnchargedShots = 0;
#endif
}

CFFWeaponSniperRifle::~CFFWeaponSniperRifle() 
{
#ifdef GAME_DLL
	StopChargeSounds();
	if (m_hLaserDot != NULL) 
	{
		UTIL_Remove(m_hLaserDot);
		m_hLaserDot = NULL;
	}
#endif
}

void CFFWeaponSniperRifle::Precache() 
{
	BaseClass::Precache();

	// Laser dot...
	//PrecacheModel(RPG_LASER_SPRITE);

	PrecacheModel(SNIPER_DOT);
	g_iBeam = PrecacheModel(SNIPER_BEAM);
	g_iHalo = PrecacheModel(SNIPER_HALO);

	PrecacheScriptSound("SniperRifle.zoom_out");
	PrecacheScriptSound("SniperRifle.zoom_in");
	PrecacheScriptSound("SniperRifle.charged_shot");

	PrecacheScriptSound("Sniper.Hit");
	PrecacheScriptSound("Sniper.Gib");

	PrecacheScriptSound(SNIPERRIFLE_CHARGE_START);
	PrecacheScriptSound(SNIPERRIFLE_CHARGE_LOOP);
}

bool CFFWeaponSniperRifle::Deploy() 
{
	m_bZoomed = false;
	m_bInFire = false;

#ifdef CLIENT_DLL
	m_flNextZoomTime = m_flZoomTime = 0;
	FF_SendHint( SNIPER_SR, 1, PRIORITY_LOW, "#FF_HINT_SNIPER_SR" );
#endif

	return BaseClass::Deploy();
}

bool CFFWeaponSniperRifle::Holster(CBaseCombatWeapon *pSwitchingTo) 
{
	// 0001569: Sniper rifle charge/Quickswap
	// Commented out these two lines.  If these are set to false when the function starts, then the holstering logic
	// is never run later on.  Not sure about discrepancies between client/server?  I'll lob 'em in at end of function instead ---> Defrag
	
	//m_bZoomed = false;
	//m_bInFire = false;

#ifdef CLIENT_DLL
	m_flNextZoomTime = m_flZoomTime = 0;
	engine->ClientCmd("fov 0\n");
#endif

#ifdef GAME_DLL
	StopChargeSounds();
	// Supposed to be GetOwnerEntity()?
	CFFPlayer *pPlayer = ToFFPlayer(GetOwner());

	if (pPlayer == NULL) 
		return BaseClass::Holster(pSwitchingTo);

	if (m_bInFire) 
	{
		// reset the data
		m_bInFire = false;
		const CFFWeaponInfo &pWeaponInfo = GetFFWpnData();
		m_flNextPrimaryAttack = gpGlobals->curtime + pWeaponInfo.m_flCycleTime;

		// remove the laser as it's not needed anymore
		UTIL_Remove(m_hLaserDot);

		// and make the player go the right speed
		pPlayer->RemoveSpeedEffect(SE_SNIPERRIFLE);
	}

	// zoom back out when weapons are changed
	if (m_bZoomed) 
		ToggleZoom();
#endif

	m_bZoomed = false;
	m_bInFire = false;

	return BaseClass::Holster(pSwitchingTo);
}

void CFFWeaponSniperRifle::PrimaryAttack() 
{
	// Yes stuff will go in here
	//BaseClass::PrimaryAttack();
	// See: ItemBusyFrame / ItemPostFrame
}

void CFFWeaponSniperRifle::Fire() 
{
	CFFPlayer *pPlayer = GetPlayerOwner();
	const CFFWeaponInfo &pWeaponInfo = GetFFWpnData();	

	float flSniperRifleCharge = clamp(gpGlobals->curtime - m_flFireStartTime - FF_SNIPER_CHARGEDELAY, 0, FF_SNIPER_MAXCHARGE );

// Jiggles: Sends a hint if the user fires three consecutive uncharged shots
#ifdef CLIENT_DLL
	if ( flSniperRifleCharge < 0.2 )
	{
		m_iUnchargedShots++;
		if ( m_iUnchargedShots == 3 )
			FF_SendHint( SNIPER_NOCHARGE, 3, PRIORITY_NORMAL, "#FF_HINT_SNIPER_NOCHARGE" );
	}
	else
		m_iUnchargedShots = 0;
#endif
// end hint code

	//DevMsg("FIRE IN THE HOLE(%.2f multiplier) !\n", flSniperRifleCharge);

	// Does TFC have any sort of autoaiming for sniper rifle?
	// #define WEINER_SNIPER from tf_defs.h suggests perhaps
	// We could do something like the follows
	// (providing we fix ShouldAutoaim()):

	//QAngle angAiming;
	//VectorAngles(pPlayer->GetAutoaimVector(AUTOAIM_5DEGREES), angAiming);

	FX_FireBullets(
		pPlayer->entindex(), 
		pPlayer->Weapon_ShootPosition(), 
		pPlayer->EyeAngles(), 
		GetWeaponID(), 
		Primary_Mode, 
		CBaseEntity::GetPredictionRandomSeed() & 255, 
		pWeaponInfo.m_flBulletSpread, 
		flSniperRifleCharge
		);

	// TODO: Maybe FX_FireBullets is not a good idea

	//WeaponSound(SINGLE);
}

//-----------------------------------------------------------------------------
// Purpose: 
//			TODO: Really need to fix this!!!!
//-----------------------------------------------------------------------------
void CFFWeaponSniperRifle::ToggleZoom() 
{
#ifdef CLIENT_DLL
	if (m_flNextZoomTime > gpGlobals->curtime)
		return;

	m_flNextZoomTime = gpGlobals->curtime + 0.2f;
	m_flZoomTime = gpGlobals->tickcount * gpGlobals->interval_per_tick;

	m_bZoomed = !m_bZoomed;
	
	C_FFPlayer *pPlayer = GetPlayerOwner();

	if (pPlayer)
	{
		CSingleUserRecipientFilter filter(pPlayer);
		EmitSound(filter, pPlayer->entindex(), m_bZoomed ? "SniperRifle.zoom_in" : "SniperRifle.zoom_out");
	}

	// Set the fov cvar (which we ignore on the client) so that the server is up
	// to date. Not the best way of doing it REALLY
	engine->ClientCmd(m_bZoomed ? "fov 25\n" : "fov 0\n");
#else
	if (m_flNextZoomTime > gpGlobals->curtime)
	return;
	m_flNextZoomTime = gpGlobals->curtime + 0.2f;
	m_bZoomed = !m_bZoomed;
	CFFPlayer* pPlayer = GetPlayerOwner();
	if (pPlayer)
	{
		const char* pszZoomSound = m_bZoomed ? "SniperRifle.zoom_in" : "SniperRifle.zoom_out";
		CPASAttenuationFilter filter(pPlayer, pszZoomSound);
		filter.RemoveRecipient(pPlayer);
		CSoundParameters params;
		if (GetParametersForSound(pszZoomSound, params, NULL))
		{
			EmitSound_t ep(params);
			ep.m_flVolume = clamp(ep.m_flVolume * 3.0f, 0.0f, 1.0f);
			ep.m_SoundLevel = (soundlevel_t)81;
			pPlayer->EmitSound(filter, pPlayer->entindex(), ep);
		}
		else
		{
			pPlayer->EmitSound(filter, pPlayer->entindex(), pszZoomSound);
		}
	}
#endif
}


//-----------------------------------------------------------------------------
// Purpose: 
//-----------------------------------------------------------------------------
void CFFWeaponSniperRifle::ItemBusyFrame() 
{
	// Allow zoom toggling even when we're reloading
	CheckZoomToggle();
	//CheckFire();

	// Bug fix for #0000210: When radio tag rifle out of ammo, weapon slot doesn't auto switch to new weapon
	BaseClass::ItemBusyFrame();
}

void CFFWeaponSniperRifle::ItemPostFrame() 
{
	// Allow zoom toggling
	CheckZoomToggle();
	CheckFire();

	// Bug fix for #0000210: When radio tag rifle out of ammo, weapon slot doesn't auto switch to new weapon
	// Added check so this doesn't go crazy.
	CFFPlayer *pPlayer = GetPlayerOwner();

	if (pPlayer && pPlayer->GetAmmoCount(GetPrimaryAmmoType()) <= 0) 
		HandleFireOnEmpty();

	if (!(pPlayer->m_nButtons & IN_ATTACK))
		WeaponIdle();
}


// ---------------------------------------------------------------------------
void CFFWeaponSniperRifle::CheckFire() 
{
	CFFPlayer *pPlayer = ToFFPlayer(GetOwner());
	
	// if we're currently firing, then check to see if we release
	if (m_bInFire) 
	{
		// Using m_afButtonReleased to catch the button being released rather than
		// just testing for IN_ATTACK not being pressed. This way we don't think we've
		// fird multiple times due to the latency of m_bInFire being changed by server
		//if (! (pPlayer->m_nButtons & IN_ATTACK)) 
		if (pPlayer->m_afButtonReleased & IN_ATTACK)
		{
			/* // Make sure we're on the ground
			if (pPlayer->GetFlags() & FL_ONGROUND) 
			{
				BaseClass::PrimaryAttack();
			}
			else
			{
				ClientPrint(ToBasePlayer (GetOwnerEntity()), HUD_PRINTCENTER, "#FF_MUSTBEONGROUND");
				const CFFWeaponInfo &pWeaponInfo = GetFFWpnData();
				m_flNextPrimaryAttack = gpGlobals->curtime + pWeaponInfo.m_flCycleTime;
			}*/  

			BaseClass::PrimaryAttack();

			// reset the data
			m_bInFire = false;

			// remove the laser as it's not needed anymore
#ifdef GAME_DLL
			StopChargeSounds();
			UTIL_Remove(m_hLaserDot);

			// and make the player go the right speed
			pPlayer->RemoveSpeedEffect(SE_SNIPERRIFLE);
#endif
		}
		else
		{
			// we need to update the laser
#ifdef GAME_DLL
			UpdateLaserPosition();
			float flHeld = gpGlobals->curtime - m_flFireStartTime;

			if (flHeld >= FF_SNIPER_CHARGEDELAY && flHeld - gpGlobals->interval_per_tick < FF_SNIPER_CHARGEDELAY)
				EmitChargeSound (SNIPERRIFLE_CHARGE_START);

			if (gpGlobals->curtime - m_flFireStartTime >= FF_SNIPER_CHARGEDELAY + FF_SNIPER_MAXCHARGE && gpGlobals->curtime >= m_flNextChargeLoopTime)
					{
						m_bChargeLoopPlaying = true;
						m_flNextChargeLoopTime = gpGlobals->curtime + SNIPERRIFLE_CHARGE_LOOP_LENGTH;
						EmitChargeSound (SNIPERRIFLE_CHARGE_LOOP);
					}
#endif
		}
	}
	else
	{
		if (pPlayer->m_nButtons & IN_ATTACK) 
		{
			// we shouldn't let them fire just yet
			if (m_flNextPrimaryAttack > gpGlobals->curtime) 
				return;

			// make sure they're not going too fast
			if (pPlayer->GetAbsVelocity().LengthSqr() > 400) 
				return;

			// don't allow charge when going up
			if (pPlayer->GetAbsVelocity().z > 0) 
				return;

			// make sure they have ammo
			if (pPlayer->GetAmmoCount(GetPrimaryAmmoType()) <= 0) 
				return;

			// make sure the player is slow
#ifdef GAME_DLL
			pPlayer->AddSpeedEffect(SE_SNIPERRIFLE, 999, .27, SEM_BOOLEAN);

			if (m_hLaserDot.Get()) 
				m_hLaserDot->m_flStartTime = gpGlobals->curtime;
#endif

			// set up us the variables!
			m_bInFire = true;
			m_flFireStartTime = gpGlobals->curtime;

#ifdef GAME_DLL
			m_bChargeLoopPlaying = false;
			m_flNextChargeLoopTime = 0.0f;
#endif
		}
	}
}

#ifdef GAME_DLL
void CFFWeaponSniperRifle::EmitChargeSound(const char* pszSound)
{
	CFFPlayer* pPlayer = GetPlayerOwner();
	if (!pPlayer)
		return;

	CPASAttenuationFilter filter(pPlayer->GetAbsOrigin(), (soundlevel_t)81);

	CSoundParameters params;
	if (GetParametersForSound(pszSound, params, NULL))
	{
		EmitSound_t ep(params);
		ep.m_flVolume = clamp (ep.m_flVolume * 3.0f, 0.0f, 1.0f);
		ep.m_SoundLevel = (soundlevel_t)81;
		pPlayer->EmitSound(filter, pPlayer->entindex(), ep);
	}
	else
	{
		pPlayer->EmitSound(filter, pPlayer->entindex(), pszSound);
	}
}

void CFFWeaponSniperRifle::StopChargeSounds()
{
	m_bChargeLoopPlaying = false;
	m_flNextChargeLoopTime = 0.0f;

	CBaseEntity* pOwner = GetOwnerEntity();
	if (!pOwner)
		return;

	pOwner->StopSound(SNIPERRIFLE_CHARGE_START);
	pOwner->StopSound(SNIPERRIFLE_CHARGE_LOOP);
}
#endif

void CFFWeaponSniperRifle::WeaponSound (WeaponSound_t sound_type, float soundtime)
{
	if (sound_type == SINGLE && gpGlobals->curtime - m_flFireStartTime >= FF_SNIPER_CHARGEDELAY + FF_SNIPER_MAXCHARGE)
		sound_type = WPN_DOUBLE;

	BaseClass::WeaponSound(sound_type, soundtime);
}

void CFFWeaponSniperRifle::CheckZoomToggle() 
{
	CBasePlayer *pPlayer = ToBasePlayer(GetOwner());
	
	if (pPlayer->m_afButtonPressed & IN_ATTACK2) 
	{
		//DevMsg("[sniper rifle] Toggling Zoom!\n");
		ToggleZoom();
	}
}

void CFFWeaponSniperRifle::Spawn() 
{
	// Okay putting the predicted sprite creation in here doesn't work
	// because it can't find the owner, understandably.
	BaseClass::Spawn();
}

void CFFWeaponSniperRifle::UpdateLaserPosition() 
{
#ifdef GAME_DLL
	CFFPlayer *pPlayer = GetPlayerOwner();

/*
	CBaseViewModel *pBeamEnt = static_cast<CBaseViewModel *> (pOwner->GetViewModel());

	if (m_hLaserBeam == NULL) 
	{
		m_hLaserBeam = CBeam::BeamCreate(RPG_BEAM_SPRITE, 1.0f);

		if (m_hLaserBeam == NULL) 
		{
			// We were unable to create the beam
			Assert(0);
			return;
		}

		m_hLaserBeam->EntsInit(pBeamEnt, pBeamEnt);

		int     startAttachment = LookupAttachment("laser");
		int endAttachment       = LookupAttachment("laser_end");

		m_hLaserBeam->FollowEntity(pBeamEnt);
		m_hLaserBeam->SetStartAttachment(startAttachment);
		m_hLaserBeam->SetEndAttachment(endAttachment);
		m_hLaserBeam->SetNoise(0);
		m_hLaserBeam->SetColor(255, 0, 0);
		m_hLaserBeam->SetScrollRate(0);
		m_hLaserBeam->SetWidth(0.5f);
		m_hLaserBeam->SetEndWidth(0.5f);
		m_hLaserBeam->SetBrightness(128);
		m_hLaserBeam->SetBeamFlags(SF_BEAM_SHADEIN);
	}
	else
	{
		m_hLaserBeam->SetBrightness(128);
	}
*/
	// Create the dot if needed
	if (m_hLaserDot == NULL) 
	{
		CBaseCombatCharacter *pOwner = GetOwner();
	
		if (pOwner != NULL) 
		{
			m_hLaserDot = CFFWeaponLaserDot::Create(GetAbsOrigin(), GetOwner());
			m_hLaserDot->TurnOff();

			m_hLaserDot->m_flStartTime = gpGlobals->curtime;

			UpdateLaserPosition();
		}
	}
	else
	{
		Vector	vForward;
		pPlayer->EyeVectors(&vForward);

		trace_t tr;
		UTIL_TraceLine(pPlayer->Weapon_ShootPosition(), pPlayer->Weapon_ShootPosition() + (vForward * 8192.0f), MASK_SOLID|CONTENTS_DEBRIS|CONTENTS_HITBOX, this, COLLISION_GROUP_NONE, &tr);

		// Put dot on the wall that we hit, but pull back a little
		m_hLaserDot->SetLaserPosition(tr.endpos - vForward);
		m_hLaserDot->AddEFlags(EFL_FORCE_CHECK_TRANSMIT);
	}
#endif
}

#ifdef CLIENT_DLL

extern ConVar default_fov;

//-----------------------------------------------------------------------------
// Purpose: Get the weapon's fov
//-----------------------------------------------------------------------------
float CFFWeaponSniperRifle::GetFOV()
{
	C_FFPlayer *pPlayer = GetPlayerOwner();

	if (!pPlayer)
	{
		return -1;
	}

	float deltaTime = (float) (gpGlobals->tickcount * gpGlobals->interval_per_tick - m_flZoomTime) * 5.0f;

	if (deltaTime < 1.0f)
	{
		// Random negative business
		if (deltaTime < 0)
		{
			return (m_bZoomed ? -1 : SNIPERRIFLE_ZOOMFOV);
		}

		float flFOV;

		if (m_bZoomed)
		{
			flFOV = SimpleSplineRemapVal(deltaTime, 0.0f, 1.0f, default_fov.GetFloat(), SNIPERRIFLE_ZOOMFOV);
		}
		else
		{
			flFOV = SimpleSplineRemapVal(deltaTime, 0.0f, 1.0f, SNIPERRIFLE_ZOOMFOV, default_fov.GetFloat());
		}

		return flFOV;
	}

	return (m_bZoomed ? SNIPERRIFLE_ZOOMFOV : -1);
}
#endif

//-----------------------------------------------------------------------------
// Purpose: Get the weapon's fov
//-----------------------------------------------------------------------------
float CFFWeaponSniperRifle::GetRecoilMultiplier()
{
	return clamp(gpGlobals->curtime - m_flFireStartTime, 1, FF_SNIPER_CHARGEDELAY + FF_SNIPER_MAXCHARGE);
}
