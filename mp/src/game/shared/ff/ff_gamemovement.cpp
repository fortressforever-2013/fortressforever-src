//========= Copyright © 1996-2005, Valve Corporation, All rights reserved. ============//
//
// Purpose: 
//
// $NoKeywords: $
//=============================================================================//

//========= Copyright © 1996-2001, Valve LLC, All rights reserved. ============
//
// Purpose: 
//
// $NoKeywords: $
//=============================================================================
#include "cbase.h"
#include "gamemovement.h"
#include "ff_gamerules.h"
#include "ff_shareddefs.h"
#include "in_buttons.h"
#include "movevars_shared.h"
#include "ff_mapguide.h"
#include "ff_utils.h"
#include "ff_weapon_assaultcannon.h"
#include "ff_weapon_sniperrifle.h"
#include "rumble_shared.h"

#define	STOP_EPSILON		0.1
#define	MAX_CLIP_PLANES		5

//static ConVar ffdev_headcrush_damage("ffdev_headcrush_damage", "108", FCVAR_FF_FFDEV_REPLICATED, "Straight headcrush damage; not used if usefalldamage is on");
#define HEADCRUSH_DAMAGE 108.0f
//static ConVar ffdev_headcrush_usefalldamage("ffdev_headcrush_usefalldamage", "4.0", FCVAR_FF_FFDEV_REPLICATED, "0 = off, > 0 means take FALLDAMAGE * val damage");
#define HEADCRUSH_USEFALLDAMAGE 4.0f

#ifdef CLIENT_DLL
	#include "c_ff_player.h"
#else
	#include "ff_player.h"
#endif

static ConVar sv_sharkingfriction("sv_sharkingfriction", "1", FCVAR_REPLICATED | FCVAR_CHEAT);

// When changing jump height, recalculate the FF_MUL_CONSTANT!!!
#define FF_JUMP_HEIGHT 27.5f // Modified by Mulch 10/20/2005 so we could jump on 63 but not 64 unit high stuff
#define FF_MUL_CONSTANT 209.76177f //sqrt(2.0f * 800.0f * FF_JUMP_HEIGHT);
//static ConVar FF_JUMP_HEIGHT( "ffdev_jump_height", "27.5", FCVAR_FF_FFDEV );

//static ConVar sv_trimpmultiplier("sv_trimpmultiplier", "1.4", FCVAR_REPLICATED | FCVAR_CHEAT);
#define SV_TRIMPMULTIPLIER 1.4f
//static ConVar sv_trimpdownmultiplier("sv_trimpdownmultiplier", "1.2", FCVAR_REPLICATED | FCVAR_CHEAT);
#define SV_TRIMPDOWNMULTIPLIER 1.2f
//static ConVar sv_trimpmax("sv_trimpmax", "5000", FCVAR_REPLICATED);
#define SV_TRIMPMAX 5000.0f
//static ConVar sv_trimptriggerspeed("sv_trimptriggerspeed", "550", FCVAR_REPLICATED | FCVAR_CHEAT);
#define SV_TRIMPTRIGGERSPEED 550.0f
//static ConVar sv_trimptriggerspeeddown("sv_trimptriggerspeeddown", "50", FCVAR_REPLICATED | FCVAR_CHEAT);
#define SV_TRIMPTRIGGERSPEEDDOWN 50.0f

ConVar sv_speedcaps ("sv_speedcaps", "1", FCVAR_REPLICATED | FCVAR_NOTIFY, "Enable the speed caps");

// from ff_player_shared.cpp
//extern ConVar ffdev_overpressure_slide_duration;
//extern ConVar ffdev_overpressure_slide_friction;
//extern ConVar ffdev_overpressure_slide_airaccel;
//extern ConVar ffdev_overpressure_slide_accel;
//extern ConVar ffdev_overpressure_slide_wearsoff;
//extern ConVar ffdev_overpressure_slide_wearsoff_bias;
#define OVERPRESSURE_SLIDE_DURATION 1.0f
#define OVERPRESSURE_SLIDE_FRICTION 0.0f
#define OVERPRESSURE_SLIDE_AIRACCEL 1.0f
#define OVERPRESSURE_SLIDE_ACCEL 1.0f
#define OVERPRESSURE_SLIDE_WEARSOFF 1.0f
#define OVERPRESSURE_SLIDE_WEARSOFF_BIAS 0.2f

extern bool g_bMovementOptimizations;

#ifdef CLIENT_DLL
ConVar cl_bunnyhop_disablepogojump( "cl_jumpqueue", "0.0", FCVAR_ARCHIVE | FCVAR_USERINFO, "Enables jump queue (have to let go and press jump in between concurrent jumps) if set to 1" );
#endif

class CBasePlayer;

//=============================================================================
// Overrides some CGameMovement stuff
//=============================================================================
class CFFGameMovement : public CGameMovement
{
	DECLARE_CLASS(CFFGameMovement, CGameMovement);

public:
	// CGameMovement
	virtual bool CheckJumpButton();
	virtual bool CanAccelerate();
	virtual void CheckVelocity( void );
	virtual void CategorizePosition( void );
	void WaterMove( void );
	void CheckFalling( void );
	void CheckWaterJump();
	void PlayerRoughLandingEffects( float fvol );

	// CFFGameMovement
	void FullBuildMove( void );	
	virtual void WalkMove();
	virtual void AirMove();
	void Friction();
	bool IsRampSliding( CFFPlayer *pPlayer );

	CFFGameMovement() {};
};

//-----------------------------------------------------------------------------
// Purpose: Provides TFC jump heights, trimping, doublejumps
//-----------------------------------------------------------------------------
bool CFFGameMovement::CheckJumpButton(void)
{
	CFFPlayer *ffplayer = ToFFPlayer(player);
	if(ffplayer == NULL)
	{
		return BaseClass::CheckJumpButton();
	}

	if (player->pl.deadflag)
	{
		mv->m_nOldButtons |= IN_JUMP ;	// don't jump again until released
		return false;
	}

	// so players do not spam mindless jumps as they build
	if (ffplayer->IsStaticBuilding())
	{
		mv->m_nOldButtons |= IN_JUMP;
		return false;
	}

	CFFWeaponBase * pActiveWeapon = ffplayer->GetActiveFFWeapon();
	if (pActiveWeapon && pActiveWeapon->GetWeaponID() == FF_WEAPON_SNIPERRIFLE)
	{
		CFFWeaponSniperRifle * pSniperRifle = static_cast<CFFWeaponSniperRifle*>(pActiveWeapon);
		if (pSniperRifle->IsInFire())
		{
			mv->m_nOldButtons |= IN_JUMP;
			return false;
		}
	}

	// See if we are waterjumping.  If so, decrement count and return.
	if (player->m_flWaterJumpTime)
	{
		player->m_flWaterJumpTime -= gpGlobals->frametime;
		if (player->m_flWaterJumpTime < 0)
			player->m_flWaterJumpTime = 0;

		return false;
	}

	// If we are in the water most of the way...	
	if ( player->GetWaterLevel() >= 2 )
	{
		// swimming, not jumping
		SetGroundEntity( NULL );

		if(player->GetWaterType() == CONTENTS_WATER)    // We move up a certain amount
			mv->m_vecVelocity[2] = 100;
		else if (player->GetWaterType() == CONTENTS_SLIME)
			mv->m_vecVelocity[2] = 80;

		// play swiming sound
		if ( player->m_flSwimSoundTime <= 0 )
		{
			// Don't play sound again for 1 second
			player->m_flSwimSoundTime = 1000;
			PlaySwimSound();
		}

		return false;
	}

	// No more effect
	if (player->GetGroundEntity() == NULL)
	{
		//mv->m_nOldButtons |= IN_JUMP;

		// hack to enable Q3-style jumping
		// To jump as soon as you hit the ground, the jump button must be pressed and held in the downward part
		// of your jump only -- if you start holding it during the upward part of your previous jump, it won't work.
		// This hack just clears the current state of the jump button as long as jump was not held at the time that
		// holding the jump button became "legal" again.
		// Thus, with this hack, mv->m_nOldButtons & IN_JUMP will never be set in the air unless it has been set
		// constantly ever since the player initially jumped or unless the player has re-pressed the jump button in the
		// upwards phase of their jump.
		if(!(mv->m_nOldButtons & IN_JUMP))
		{
			/*
			if(mv->m_vecVelocity[2] < 0.0f)
			{
				mv->m_nButtons &= ~IN_JUMP;
			}
			*/

			// 06/13/2005 - Mulchman (as per Defrag)
			// Clear the jump regardless of our
			// vertical velocity - so we can
			// hit jump on the upward or downward
			// part of the jump
			mv->m_nButtons &= ~IN_JUMP;
		}
//		else
//		{
//			if(ffplayer->m_iLocalSkiState == 0)
//			{
//				ffplayer->StartSkiing();
//			}
//		}
		return false;		// in air, so no effect
	}

	if (ffplayer->GetClassSlot() == CLASS_HWGUY)
	{
		CFFWeaponBase* pWeapon = ffplayer->GetActiveFFWeapon();
		if (pWeapon && pWeapon->GetWeaponID() == FF_WEAPON_ASSAULTCANNON)
		{
			if (mv->m_nButtons & IN_ATTACK)
			{
				ffplayer->m_flACNoJumpTime = gpGlobals->curtime + 0.2f;
			}
			if (gpGlobals->curtime < ffplayer->m_flACNoJumpTime)
			{
				mv->m_nButtons &= ~IN_JUMP;
				mv->m_nOldButtons |= IN_JUMP;

				return false;
			}
		}
	}

	// caes: do pogo stick!
	//if ( mv->m_nOldButtons & IN_JUMP )
	//{
	//	return false;		// don't pogo stick
	//}

	
#ifdef CLIENT_DLL
	if ( mv->m_nOldButtons & IN_JUMP && cl_bunnyhop_disablepogojump.GetBool() )
	{
		return false;		// don't pogo stick
	}
#else
	if ( mv->m_nOldButtons & IN_JUMP && (Q_atoi( engine->GetClientConVarValue( player->entindex(), "cl_jumpqueue" ) ) ) )
	{
		//DevMsg("Jumpqueue is %i\n",(Q_atoi( engine->GetClientConVarValue( player->entindex(), "cl_jumpqueue" ) ) ) );
		return false;		// don't pogo stick
	}
#endif


	// Don't allow jumping when the player is in a stasis field.
	if ( player->m_Local.m_bSlowMovement )
		return false;

	// Cannot jump will in the unduck transition.
	//if ( player->m_Local.m_bDucking && (  player->GetFlags() & FL_DUCKING ) )
	//	return false;

	// Still updating the eye position.
	//if ( player->m_Local.m_flDuckJumpTime > 0.0f )
	//	return false;

	// UNDONE: Now that we've allowed jumps to take place while unducking, we have to
	// immediately finish the unduck. This pretty much follows TFC behaviour
	// now.
	//if (player->m_Local.m_bDucking && (player->GetFlags() & FL_DUCKING))
	//{
	//	FinishUnDuck();
	//}

	// In the air now.
	SetGroundEntity( NULL );

	// Mirv: Play proper jump sounds
	//player->PlayStepSound( mv->m_vecAbsOrigin, player->m_pSurfaceData, 1.0, true );
	ffplayer->PlayJumpSound(mv->m_vecAbsOrigin, player->m_pSurfaceData, 1.0);

	// Mirv: This fixes the jump animation
	//MoveHelper()->PlayerSetAnimation( PLAYER_JUMP );
	ffplayer->DoAnimationEvent(PLAYERANIMEVENT_JUMP);

	float fGroundFactor = 1.0f;
	if (player->m_pSurfaceData)
	{
		fGroundFactor = player->m_pSurfaceData->game.jumpFactor; 
	}

	// This following dynamic cap is documented here:
	//		http://www.madabouthats.org/code-tf2/viewtopic.php?t=2360

	const float cap_soft = BHOP_CAP_SOFT * mv->m_flMaxSpeed;
	const float cap_mid = BHOP_CAP_MID * mv->m_flMaxSpeed;
	const float cap_hard = BHOP_CAP_HARD * mv->m_flMaxSpeed;
	float pcfactor = BHOP_PCFACTOR;
	float speed = FastSqrt(mv->m_vecVelocity[0] * mv->m_vecVelocity[0] + mv->m_vecVelocity[1] * mv->m_vecVelocity[1]);

	if (sv_speedcaps.GetBool() && speed > cap_soft) // apply soft cap
	{
		if (speed > cap_mid) // Slow down even more if above mid cap
			pcfactor = BHOP_PCFACTOR_MID;

		float applied_cap = (speed - cap_soft) * pcfactor + cap_soft;
		float multi = applied_cap / speed;

		mv->m_vecVelocity[0] *= multi;
		mv->m_vecVelocity[1] *= multi;

		Assert(multi <= 1.0f);
	}

	// --> Mirv: Trimp code v2.0!
	//float fMul = FF_MUL_CONSTANT;
	//float fMul = 268.3281573;
	// This is the base jump height before adding trimp/doublejump height
	float fMul = 268.6261342; //sqrt(2.0f * 800.0f * 45.1f);

	bool bTrimped = false;
	bool bDownTrimped = false;

	trace_t pm;

	// Adjusted for TFC bboxes.
	// TODO: Look at this later
	Vector vecStart = mv->m_vecAbsOrigin; // + Vector(0, 0, GetPlayerMins()[2] + 1.0f);
	Vector vecStop = vecStart - Vector(0, 0, 60.0f);
	
	TracePlayerBBox(vecStart, vecStop, MASK_PLAYERSOLID, COLLISION_GROUP_PLAYER_MOVEMENT, pm);

	// Found the floor
	if(pm.fraction != 1.0f)
	{
		// Take the lateral velocity
		Vector vecVelocity = mv->m_vecVelocity * Vector(1.0f, 1.0f, 0.0f);
		float flHorizontalSpeed = vecVelocity.Length();

		// If building, don't let them trimp!
		if( ffplayer->IsStaticBuilding() )
			flHorizontalSpeed = 0.0f;

		if (flHorizontalSpeed > 0)
			vecVelocity /= flHorizontalSpeed;

        float flDotProduct = DotProduct(vecVelocity, pm.plane.normal);
#ifdef GAME_DLL
		float flRampSlideDotProduct = DotProduct(mv->m_vecVelocity, pm.plane.normal);
#endif
		// They have to be at least moving a bit
		if (flHorizontalSpeed > SV_TRIMPTRIGGERSPEED)
		{
			// Don't do anything for flat ground or downwardly sloping (relative to motion)
			// Changed to 0.15f to make it a bit less trimpy on only slightly uneven ground
			//if (flDotProduct < -0.15f || flDotProduct > 0.15f)
			if (flDotProduct < -0.15f)
			{
				// This is one way to do it
				fMul += -flDotProduct * flHorizontalSpeed * SV_TRIMPMULTIPLIER; //0.6f;
#ifdef GAME_DLL
				DevMsg("[S] Trimp %f! Dotproduct:%f. Horizontal speed:%f. Rampslide dot.p.:%f\n", fMul, flDotProduct, flHorizontalSpeed, flRampSlideDotProduct);
#endif
				bTrimped = true;

				if (SV_TRIMPMULTIPLIER > 0)
				{
					mv->m_vecVelocity[0] *= (1.0f / SV_TRIMPMULTIPLIER );
					mv->m_vecVelocity[1] *= (1.0f / SV_TRIMPMULTIPLIER );
				}
				// This is another that'll give some different height results
				// UNDONE: Reverted back to the original way for now
				//Vector reflect = mv->m_vecVelocity + (-2.0f * pm.plane.normal * DotProduct(mv->m_vecVelocity, pm.plane.normal));
				//float flSpeedAmount = clamp((flLength - 400.0f) / 800.0f, 0, 1.0f);
				//fMul += reflect.z * flSpeedAmount;
			}
		}
		// trigger downwards trimp at any speed
		if (flHorizontalSpeed > SV_TRIMPTRIGGERSPEEDDOWN)
		{
			if (flDotProduct > 0.15f) // AfterShock: travelling downwards onto a downward ramp - give boost horizontally
			{
				// This is one way to do it
				//mv->m_vecVelocity[1] += -flDotProduct * mv->m_vecVelocity[2] * sv_trimpmultiplier.GetFloat(); //0.6f;
				//mv->m_vecVelocity[0] += -flDotProduct * mv->m_vecVelocity[2] * sv_trimpmultiplier.GetFloat(); //0.6f;
				//mv->m_vecVelocity[1] += -flDotProduct * fMul * sv_trimpmultiplier.GetFloat(); //0.6f;
				//mv->m_vecVelocity[0] += -flDotProduct * fMul * sv_trimpmultiplier.GetFloat(); //0.6f;
				mv->m_vecVelocity[1] *= SV_TRIMPDOWNMULTIPLIER; //0.6f;
				mv->m_vecVelocity[0] *= SV_TRIMPDOWNMULTIPLIER; //0.6f;
#ifdef GAME_DLL
				DevMsg("[S] Down Trimp %f! Dotproduct:%f, upwards vel:%f, vel 1:%f, vel 0:%f\n", fMul, flDotProduct,mv->m_vecVelocity[2],mv->m_vecVelocity[1],mv->m_vecVelocity[0]);
#endif
				bDownTrimped = true;

				if (SV_TRIMPMULTIPLIER > 0)
				{
					fMul *= (1.0f / SV_TRIMPDOWNMULTIPLIER );
				}
				// This is another that'll give some different height results
				// UNDONE: Reverted back to the original way for now
				//Vector reflect = mv->m_vecVelocity + (-2.0f * pm.plane.normal * DotProduct(mv->m_vecVelocity, pm.plane.normal));
				//float flSpeedAmount = clamp((flLength - 400.0f) / 800.0f, 0, 1.0f);
				//fMul += reflect.z * flSpeedAmount;
			}
		}
	}
	// <-- Mirv: Trimp code v2.0!

	if (!bTrimped)
	{
		speed = FastSqrt(mv->m_vecVelocity[0] * mv->m_vecVelocity[0] + mv->m_vecVelocity[1] * mv->m_vecVelocity[1]);

		// apply skim cap
		if (sv_speedcaps.GetBool() && speed > cap_hard)
		{
			float applied_cap = BHOP_CAP_HARD * mv->m_flMaxSpeed;; 
			float multi = applied_cap / speed;

			mv->m_vecVelocity[0] *= multi;
			mv->m_vecVelocity[1] *= multi;

			Assert(multi <= 1.0f);
		}
	}

	//// Acclerate upward
	//// If we are ducking...
	//float startz = mv->m_vecVelocity[2];
	//if ((player->m_Local.m_bDucking ) || (player->GetFlags() & FL_DUCKING))
	//{
	//	// d = 0.5 * g * t^2		- distance traveled with linear accel
	//	// t = sqrt(2.0 * 45 / g)	- how long to fall 45 units
	//	// v = g * t				- velocity at the end (just invert it to jump up that high)
	//	// v = g * sqrt(2.0 * 45 / g )
	//	// v^2 = g * g * 2.0 * 45 / g
	//	// v = sqrt( g * 2.0 * 45 )
	//	mv->m_vecVelocity[2] = fGroundFactor * fMul;  // 2 * gravity * height
	//}
	//else
	//{
	//	//mv->m_vecVelocity[2] += flGroundFactor * flMul;  // 2 * gravity * height
	//	mv->m_vecVelocity[2] = fGroundFactor * fMul;  // 2 * gravity * height
	//}

	// Double jump - but don't allow double jumps while building, please!
	if( ffplayer->m_bCanDoubleJump && !ffplayer->IsStaticBuilding() )
	{
		float flElapsed = ffplayer->m_flNextJumpTimeForDouble - gpGlobals->curtime;

		if (flElapsed > 0 && flElapsed < 0.4f)
		{
			// AfterShock: Add a set amount for a double jump (dont multiply)
			fMul += 190.0f;

#ifdef GAME_DLL
			DevMsg("[S] Double jump %f!\n", fMul);
#else
			//DevMsg("[C] Double jump %f!\n", fMul);
#endif

			ffplayer->m_bCanDoubleJump = false;
		}

		ffplayer->m_flNextJumpTimeForDouble = gpGlobals->curtime + 0.5f;
	}

	// --> Mirv: Add on new velocity
	if( mv->m_vecVelocity[2] < 0 )
		mv->m_vecVelocity[2] = 0;
//	if (fMul > 500)
//		DevMsg("[S] vert velocity_old %f!\n", mv->m_vecVelocity[2]);
		
	// This is commented out because trimp code was getting called twice and doubling the effect sometimes.
	//mv->m_vecVelocity[2] += fMul;
	mv->m_vecVelocity[2] = fMul;

//	if (fMul > 500)
//		DevMsg("[S] vert velocity %f!\n", mv->m_vecVelocity[2]);
				
	mv->m_vecVelocity[2] = min(mv->m_vecVelocity[2], SV_TRIMPMAX);
//	if (fMul > 500)
//		DevMsg("[S] vert velocity2 %f!\n", mv->m_vecVelocity[2]);
	
	// <-- Mirv: Add on new velocity

	FinishGravity();

	// Flag that we jumped.
	mv->m_nOldButtons |= IN_JUMP;	// don't jump again until released
	return true;
}

void CFFGameMovement::CategorizePosition()
{
	BaseClass::CategorizePosition();

#ifdef GAME_DLL
	CFFPlayer *pFFPlayer = ToFFPlayer(player);
	if ( pFFPlayer->m_flMancannonTime > 0.0f && ( player->GetGroundEntity() != NULL || player->GetWaterLevel() > WL_Feet ) )
	{
		// reset jump pad time so that it stops conc speed limiting
		// once you're firmly on the ground or in water
		pFFPlayer->m_flMancannonTime = 0.0f;
	}
#endif
}

void CFFGameMovement::WaterMove( void )
{
	int		i;
	Vector	wishvel;
	float	wishspeed;
	Vector	wishdir;
	Vector	start, dest;
	Vector  temp;
	trace_t	pm;
	float speed, newspeed, addspeed, accelspeed;
	Vector forward, right, up;

	AngleVectors (mv->m_vecViewAngles, &forward, &right, &up);  // Determine movement angles

	//
	// user intentions
	//
	for (i=0 ; i<3 ; i++)
	{
		// Bug #0000964: +moveup/+movedown don't work
		// Hey, get some up velocity wishing going on to buddy! Don't forget about us +moveup/+movedown users!
		wishvel[i] = forward[i] * mv->m_flForwardMove + right[i] * mv->m_flSideMove + up[i] * mv->m_flUpMove;
	}

	bool bIsSharking = false;
	// --> Mirv: Sharking fix
	// if we have the jump key down, move us up as well
	if (mv->m_nButtons & IN_JUMP)
	{
		//wishvel[2] += mv->m_flClientMaxSpeed;
		mv->m_vecVelocity[2] = 100.0f;
		bIsSharking = true;
	}
	// <-- Mirv: Trimping fix

	// Sinking after no other movement occurs
	if (!mv->m_flForwardMove && !mv->m_flSideMove && !mv->m_flUpMove && player->GetGroundEntity() == NULL)	// |-- Mirv: But only when not on ground, to fix #0000432: Standing underwater on a slope causes player to slip
	{
		wishvel[2] -= 60;		// drift towards bottom
	}
	else  // Go straight up by upmove amount.
	{
		// --> Mirv: No lets not do this (trackerid: 0000945)
		// exaggerate upward movement along forward as well
		/*float upwardMovememnt = mv->m_flForwardMove * forward.z * 2;
		upwardMovememnt = clamp( upwardMovememnt, 0.f, mv->m_flClientMaxSpeed );
		wishvel[2] += mv->m_flUpMove + upwardMovememnt;*/
		// <--
	}

	// Copy it over and determine speed
	VectorCopy (wishvel, wishdir);
	wishspeed = VectorNormalize(wishdir);

	// --> Jon: cap swimming speed if cloaked
	float flMaxSpeed = mv->m_flMaxSpeed;
	if (ToFFPlayer(player)->IsCloaked())
		flMaxSpeed = SPY_MAXCLOAKSPEED;

	// Cap speed.
	if (wishspeed > flMaxSpeed)
	{
		VectorScale(wishvel, flMaxSpeed / wishspeed, wishvel);
		wishspeed = flMaxSpeed;
	}
	// <--

	// Slow us down a bit.
	wishspeed *= 0.8;

	// Water friction
	VectorCopy(mv->m_vecVelocity, temp);
	speed = VectorNormalize(temp);
	if (speed)
	{
		if (!bIsSharking)
			newspeed = speed - gpGlobals->frametime * speed * /*sv_friction.GetFloat()*/ 4.0f * /*player->m_surfaceFriction*/ 1.0f;	// |-- Mirv: More TFC Feeling (tm) friction
		else
			newspeed = speed - gpGlobals->frametime * speed * sv_sharkingfriction.GetFloat() * /*player->m_surfaceFriction*/ 1.0f;

		if (newspeed < 0.1f)
		{
			newspeed = 0;
		}

		VectorScale (mv->m_vecVelocity, newspeed/speed, mv->m_vecVelocity);
	}
	else
	{
		newspeed = 0;
	}

	// water acceleration
	if (wishspeed >= 0.1f)  // old !
	{
		addspeed = wishspeed - newspeed;
		if (addspeed > 0)
		{
			VectorNormalize(wishvel);
			accelspeed = sv_accelerate.GetFloat() * wishspeed * gpGlobals->frametime * /*player->m_surfaceFriction*/ 1.0f;	// |-- Mirv: More TFC Feeling (tm) friction
			if (accelspeed > addspeed)
			{
				accelspeed = addspeed;
			}

			for (i = 0; i < 3; i++)
			{
				float deltaSpeed = accelspeed * wishvel[i];
				mv->m_vecVelocity[i] += deltaSpeed;
				mv->m_outWishVel[i] += deltaSpeed;
			}
		}
	}

	VectorAdd (mv->m_vecVelocity, player->GetBaseVelocity(), mv->m_vecVelocity);

	// Now move
	// assume it is a stair or a slope, so press down from stepheight above
	VectorMA (mv->GetAbsOrigin(), gpGlobals->frametime, mv->m_vecVelocity, dest);

	TracePlayerBBox( mv->GetAbsOrigin(), dest, PlayerSolidMask(), COLLISION_GROUP_PLAYER_MOVEMENT, pm );
	if ( pm.fraction == 1.0f )
	{
		VectorCopy( dest, start );
		if ( player->m_Local.m_bAllowAutoMovement )
		{
			start[2] += player->m_Local.m_flStepSize + 1;
		}

		TracePlayerBBox( start, dest, PlayerSolidMask(), COLLISION_GROUP_PLAYER_MOVEMENT, pm );

		if (!pm.startsolid && !pm.allsolid)
		{	
			float stepDist = pm.endpos.z - mv->GetAbsOrigin().z;
			mv->m_outStepHeight += stepDist;
			// walked up the step, so just keep result and exit
			mv->SetAbsOrigin( pm.endpos );
			VectorSubtract( mv->m_vecVelocity, player->GetBaseVelocity(), mv->m_vecVelocity );
			return;
		}

		// Try moving straight along out normal path.
		TryPlayerMove();
	}
	else
	{
		if ( !player->GetGroundEntity() )
		{
			TryPlayerMove();
			VectorSubtract( mv->m_vecVelocity, player->GetBaseVelocity(), mv->m_vecVelocity );
			return;
		}

		StepMove( dest, pm );
	}

	VectorSubtract( mv->m_vecVelocity, player->GetBaseVelocity(), mv->m_vecVelocity );
}

void CFFGameMovement::CheckFalling( void )
{
	CFFPlayer *pPlayer = ToFFPlayer( player );

	// Jiggles: To stop players from double jumping off other players
	if (player->GetGroundEntity() && player->GetGroundEntity()->IsPlayer())
		pPlayer->m_bCanDoubleJump = false;
	else
		pPlayer->m_bCanDoubleJump = true;

	// this function really deals with landing, not falling, so early out otherwise
	if (pPlayer->GetGroundEntity() == NULL || pPlayer->m_Local.m_flFallVelocity <= 0)
		return;

	if (!IsDead() && pPlayer->m_Local.m_flFallVelocity >= PLAYER_FALL_PUNCH_THRESHOLD)
	{
		bool bAlive = true;
		float fvol = 0.5;

		if (pPlayer->GetWaterLevel() > 0)
		{
			// They landed in water.
			fvol = 0.0f;
		}
		else
		{
			// Scale it down if we landed on something that's floating...
			if (pPlayer->GetGroundEntity()->IsFloating())
			{
				pPlayer->m_Local.m_flFallVelocity -= PLAYER_LAND_ON_FLOATING_OBJECT;
			}

			//
			// They hit the ground.
			//
			if (pPlayer->GetGroundEntity()->GetAbsVelocity().z < 0.0f)
			{
				// Player landed on a descending object. Subtract the velocity of the ground entity.
				pPlayer->m_Local.m_flFallVelocity += pPlayer->GetGroundEntity()->GetAbsVelocity().z;
				pPlayer->m_Local.m_flFallVelocity = MAX(0.1f, pPlayer->m_Local.m_flFallVelocity);
			}

			if (pPlayer->m_Local.m_flFallVelocity > PLAYER_MAX_SAFE_FALL_SPEED)
			{
				//
				// If they hit the ground going this fast they may take damage (and die).
				//
				bAlive = MoveHelper()->PlayerFallingDamage();
				fvol = 1.0;
			}
			else if (pPlayer->m_Local.m_flFallVelocity > PLAYER_MAX_SAFE_FALL_SPEED / 2)
			{
				// 0000608: Makes dropping damage sound from heights that dont inflict damage
				fvol = 0.85;
			}
			else if (pPlayer->m_Local.m_flFallVelocity < PLAYER_MIN_BOUNCE_SPEED)
			{
				fvol = 0;
			}
		}

		if (pPlayer->m_Local.m_flFallVelocity > PLAYER_MAX_SAFE_FALL_SPEED / 2)
		{
			CPASFilter filter(pPlayer->GetAbsOrigin());
			filter.UsePredictionRules();
			pPlayer->m_Local.m_flFallVelocity <= PLAYER_MAX_SAFE_FALL_SPEED
				? pPlayer->EmitSound(filter, pPlayer->entindex(), "Player.JumpLanding")
				: PlayerRoughLandingEffects(fvol);
		}

		if (bAlive)
		{
			MoveHelper()->PlayerSetAnimation(PLAYER_WALK);
		}
	}

	// let any subclasses know that the player has landed and how hard
	OnLand(pPlayer->m_Local.m_flFallVelocity);

	//
	// Clear the fall velocity so the impact doesn't happen again.
	//
	pPlayer->m_Local.m_flFallVelocity = 0;

	//BaseClass::CheckFalling();
}

void CFFGameMovement::CheckWaterJump( void )
{
	Vector	flatforward;
	Vector forward;
	Vector	flatvelocity;
	float curspeed;

	AngleVectors( mv->m_vecViewAngles, &forward );  // Determine movement angles

	// Already water jumping.
	if (player->m_flWaterJumpTime)
		return;

	// Don't hop out if we just jumped in
	if (mv->m_vecVelocity[2] < -180)
		return; // only hop out if we are moving up

	// See if we are backing up
	flatvelocity[0] = mv->m_vecVelocity[0];
	flatvelocity[1] = mv->m_vecVelocity[1];
	flatvelocity[2] = 0;

	// Must be moving
	curspeed = VectorNormalize( flatvelocity );
	
	// see if near an edge
	flatforward[0] = forward[0];
	flatforward[1] = forward[1];
	flatforward[2] = 0;
	VectorNormalize (flatforward);

	// Are we backing into water from steps or something?  If so, don't pop forward
	if ( curspeed != 0.0 && ( DotProduct( flatvelocity, flatforward ) < 0.0 ) )
	{
		//DevMsg( "[Movement] (curspeed == 0.0) && (DotProduct(flatvelocity, flatforward) >= 0.0)\n" );
		return;
	}

	//DevMsg( "[Movement] DotProduct( flatvelocity, flatforward ): %f\n", DotProduct( flatvelocity, flatforward ) );

	Vector vecStart;
	// Start line trace at waist height (using the center of the player for this here)

	vecStart = mv->GetAbsOrigin() /*+ (GetPlayerMins() + GetPlayerMaxs() ) * 0.5*/;	// |-- Mirv: AbsOrigin is already centred now

	Vector vecEnd;
	VectorMA( vecStart, 24.0f, flatforward, vecEnd );
	
	trace_t tr;
	TracePlayerBBox( vecStart, vecEnd, PlayerSolidMask(), COLLISION_GROUP_PLAYER_MOVEMENT, tr );
	if ( tr.fraction < 1.0 )		// solid at waist
	{
		IPhysicsObject *pPhysObj = tr.m_pEnt->VPhysicsGetObject();
		if ( pPhysObj )
		{
			if ( pPhysObj->GetGameFlags() & FVPHYSICS_PLAYER_HELD )
				return;
		}

		vecStart.z = mv->GetAbsOrigin().z + player->GetViewOffset().z + WATERJUMP_HEIGHT + (GetPlayerMaxs().z - GetPlayerMins().z) * 0.5f; // |-- Mirv: Add on half of bbox too now that we're centred around it

		VectorMA( vecStart, 24.0f, flatforward, vecEnd );
		VectorMA( vec3_origin, -50.0f, tr.plane.normal, player->m_vecWaterJumpVel );

		TracePlayerBBox( vecStart, vecEnd, PlayerSolidMask(), COLLISION_GROUP_PLAYER_MOVEMENT, tr );
		if ( tr.fraction == 1.0 )		// open at eye level
		{
			// Now trace down to see if we would actually land on a standable surface.
			VectorCopy( vecEnd, vecStart );
			vecEnd.z -= 1024.0f;
			TracePlayerBBox( vecStart, vecEnd, PlayerSolidMask(), COLLISION_GROUP_PLAYER_MOVEMENT, tr );

			if ( ( tr.fraction < 1.0f ) && ( tr.plane.normal.z >= 1.0 ) )	// Jiggles: Was "tr.plain.normal.z >= 0.7"
																			//	    I changed it to 1.0 to try and prevent the water jump
																			//		from triggering when the player was merely walking out 
																			//		of the water on a slope (see Mantis issue 1164)
			{
				mv->m_vecVelocity[2] = /*256.0f*/ /*320.0f*/ 380.0f;			// Push up
				mv->m_nOldButtons |= IN_JUMP;		// Don't jump again until released
				player->AddFlag( FL_WATERJUMP );
				player->m_flWaterJumpTime = 2000.0f;	// Do this for 2 seconds
			}
		}
	}
}

void CFFGameMovement::PlayerRoughLandingEffects( float fvol )
{
	if ( fvol > 0.0 )
	{
		// --> Mirv: Use a fall sound, and reduce the volume for spies
		CFFPlayer *pFFPlayer = ToFFPlayer(player);
		Assert(pFFPlayer);

		pFFPlayer->PlayFallSound(mv->m_vecAbsOrigin, player->m_pSurfaceData, fvol);
		
		// Play landing sound right away.
		// #0000599: footstep continues to play after cratering
		// #0000401: Oddity with the fall sound.
		pFFPlayer->m_flStepSoundTime = gpGlobals->curtime + 0.600f;
		pFFPlayer->m_flJumpTime = gpGlobals->curtime + 0.600f; // bug?


		// Play step sound for current texture.
		//	player->PlayStepSound( mv->m_vecAbsOrigin, player->m_pSurfaceData, fvol, true );
		// <-- Mirv: Use a fall sound, and reduce the volume for spies

		//
		// Knock the screen around a little bit, temporary effect.
		//
		player->m_Local.m_vecPunchAngle.Set( ROLL, player->m_Local.m_flFallVelocity * 0.013 );

		if ( player->m_Local.m_vecPunchAngle[PITCH] > 8 )
		{
			player->m_Local.m_vecPunchAngle.Set( PITCH, 8 );
		}

		if (fvol == 1.0f)
		{
#ifdef GAME_DLL
			if ( player->GetGroundEntity() && player->GetGroundEntity()->IsPlayer() )
			{
				CFFPlayer *pCrushedPlayer = ToFFPlayer( player->GetGroundEntity() );

				if (pCrushedPlayer && pCrushedPlayer != player)
				{
					float flCrushDamage = 0.0f;
					if (HEADCRUSH_USEFALLDAMAGE > 0)
					{
						float flFallDamage = g_pGameRules->FlPlayerFallDamage(player);
						flCrushDamage = flFallDamage * HEADCRUSH_USEFALLDAMAGE;
					}
					else
					{
						flCrushDamage = HEADCRUSH_DAMAGE;
					}

					int bitsDamageType = DMG_DIRECT;
					if (FF_IsAirshot(pCrushedPlayer))
						bitsDamageType |= DMG_AIRSHOT;

					CTakeDamageInfo info(player, player, flCrushDamage, bitsDamageType, DAMAGETYPE_HEADCRUSH);
					pCrushedPlayer->TakeDamage(info);
				}
			}
#endif
		}

#if !defined( CLIENT_DLL )
		player->RumbleEffect( ( fvol > 0.85f ) ? ( RUMBLE_FALL_LONG ) : ( RUMBLE_FALL_SHORT ), 0, RUMBLE_FLAGS_NONE );
#endif
	}
}

//-----------------------------------------------------------------------------
// Purpose: Movement while building in Fortress Forever
//-----------------------------------------------------------------------------
void CFFGameMovement::FullBuildMove( void )
{
	CFFPlayer *pPlayer = ToFFPlayer( player );
	if( !pPlayer )
		return;

	// Don't care if dead or not building...
	if( !pPlayer->IsStaticBuilding() || !pPlayer->IsAlive() )
		return;
	
	// Don't care if under water...
	if( pPlayer->GetWaterLevel() > WL_Feet )
		return;

	// Finally, allow jumping

	StartGravity();

	// Was jump button pressed?
	if( mv->m_nButtons & IN_JUMP )
	{
		CheckJumpButton();
	}
	else
	{
		mv->m_nOldButtons &= ~IN_JUMP;
	}

	// Reset these so we stay in place
	mv->m_flSideMove = 0.0f;
	mv->m_flForwardMove = 0.0f;
	mv->m_vecVelocity[ 0 ] = 0.0f;
	mv->m_vecVelocity[ 1 ] = 0.0f;

	CheckVelocity();

	if( pPlayer->GetGroundEntity() != NULL )
	{
		WalkMove();
	}
	else
	{
		AirMove();  // Take into account movement when in air.
	}

	CategorizePosition();

	FinishGravity();

	// Does nothing, but makes me feel happy.
	BaseClass::FullBuildMove();
}

//-----------------------------------------------------------------------------
// Purpose: 
//-----------------------------------------------------------------------------
void CFFGameMovement::WalkMove( void )
{
	Vector wishvel;
	float spd;
	float fmove, smove;
	Vector wishdir;
	float wishspeed;

	Vector dest;
	trace_t pm;
	Vector forward, right, up;
	
	CFFPlayer *pFFPlayer = ToFFPlayer( player );
	if( !pFFPlayer )
		return;

	AngleVectors (mv->m_vecViewAngles, &forward, &right, &up);  // Determine movement angles

	CHandle< CBaseEntity > oldground;
	oldground = player->GetGroundEntity();
	
	// Copy movement amounts
	fmove = mv->m_flForwardMove;
	smove = mv->m_flSideMove;
	
	// Zero out z components of movement vectors
	if ( g_bMovementOptimizations )
	{
		if ( forward[2] != 0 )
		{
			forward[2] = 0;
			VectorNormalize( forward );
		}

		if ( right[2] != 0 )
		{
			right[2] = 0;
			VectorNormalize( right );
		}
	}
	else
	{
		forward[2] = 0;
		right[2]   = 0;
		
		VectorNormalize (forward);  // Normalize remainder of vectors.
		VectorNormalize (right);    // 
	}

	for (int i=0 ; i<2 ; i++)       // Determine x and y parts of velocity
		wishvel[i] = forward[i]*fmove + right[i]*smove;
	
	wishvel[2] = 0;             // Zero out z part of velocity

	VectorCopy (wishvel, wishdir);   // Determine maginitude of speed of move
	wishspeed = VectorNormalize(wishdir);

	//
	// Clamp to server defined max speed
	//
	if ((wishspeed != 0.0f) && (wishspeed > mv->m_flMaxSpeed))
	{
		VectorScale (wishvel, mv->m_flMaxSpeed/wishspeed, wishvel);
		wishspeed = mv->m_flMaxSpeed;
	}

	// Set pmove velocity
	mv->m_vecVelocity[2] = 0;
	if (pFFPlayer->IsSliding())
	{
		float accel = OVERPRESSURE_SLIDE_ACCEL;
		if (OVERPRESSURE_SLIDE_WEARSOFF)
		{
			float dt = OVERPRESSURE_SLIDE_DURATION - ( pFFPlayer->m_flSlidingTime - gpGlobals->curtime );
			float percent = clamp(dt / OVERPRESSURE_SLIDE_DURATION, 0.0f, 1.0f);
			percent = Bias( percent, OVERPRESSURE_SLIDE_WEARSOFF_BIAS );
			accel = Lerp( percent, min(OVERPRESSURE_SLIDE_ACCEL,sv_accelerate.GetFloat()), max(OVERPRESSURE_SLIDE_ACCEL,sv_accelerate.GetFloat()) );
		}

		Accelerate ( wishdir, wishspeed, accel );
	}
	else
	{
		Accelerate( wishdir, wishspeed, sv_accelerate.GetFloat() );
	}
	mv->m_vecVelocity[2] = 0;
// // Breaks ramp slides and wallboosts but fixes zigzagging, stright from TF2SDK
//	float flGroundSpeed2D = mv->m_vecVelocity.Length2D();
//	if (flGroundSpeed2D > mv->m_flMaxSpeed)
//	{
//		float flScale = mv->m_flMaxSpeed / flGroundSpeed2D;
//		mv->m_vecVelocity.x *= flScale;
//		mv->m_vecVelocity.y *= flScale;
//	}

	// Add in any base velocity to the current velocity.
	VectorAdd (mv->m_vecVelocity, player->GetBaseVelocity(), mv->m_vecVelocity );

	spd = VectorLength( mv->m_vecVelocity );

	if ( spd < 1.0f )
	{
		mv->m_vecVelocity.Init();
		// Now pull the base velocity back out.   Base velocity is set if you are on a moving object, like a conveyor (or maybe another monster?)
		VectorSubtract( mv->m_vecVelocity, player->GetBaseVelocity(), mv->m_vecVelocity );
		return;
	}

	// first try just moving to the destination	
	dest[0] = mv->m_vecAbsOrigin[0] + mv->m_vecVelocity[0]*gpGlobals->frametime;
	dest[1] = mv->m_vecAbsOrigin[1] + mv->m_vecVelocity[1]*gpGlobals->frametime;	
	dest[2] = mv->m_vecAbsOrigin[2];

	// first try moving directly to the next spot
	TracePlayerBBox( mv->m_vecAbsOrigin, dest, PlayerSolidMask(), COLLISION_GROUP_PLAYER_MOVEMENT, pm );

	// If we made it all the way, then copy trace end as new player position.
	mv->m_outWishVel += wishdir * wishspeed;

	if ( pm.fraction == 1 )
	{
		VectorCopy( pm.endpos, mv->m_vecAbsOrigin );
		// Now pull the base velocity back out.   Base velocity is set if you are on a moving object, like a conveyor (or maybe another monster?)
		VectorSubtract( mv->m_vecVelocity, player->GetBaseVelocity(), mv->m_vecVelocity );

		StayOnGround();
		return;
	}

	// Don't walk up stairs if not on ground.
	if ( oldground == NULL && player->GetWaterLevel()  == 0 )
	{
		// Now pull the base velocity back out.   Base velocity is set if you are on a moving object, like a conveyor (or maybe another monster?)
		VectorSubtract( mv->m_vecVelocity, player->GetBaseVelocity(), mv->m_vecVelocity );
		return;
	}

	// If we are jumping out of water, don't do anything more.
	if ( player->m_flWaterJumpTime )         
	{
		// Now pull the base velocity back out.   Base velocity is set if you are on a moving object, like a conveyor (or maybe another monster?)
		VectorSubtract( mv->m_vecVelocity, player->GetBaseVelocity(), mv->m_vecVelocity );
		return;
	}

	StepMove( dest, pm );

	// Now pull the base velocity back out.   Base velocity is set if you are on a moving object, like a conveyor (or maybe another monster?)
	VectorSubtract( mv->m_vecVelocity, player->GetBaseVelocity(), mv->m_vecVelocity );

	StayOnGround();
}

//-----------------------------------------------------------------------------
// Purpose: 
//-----------------------------------------------------------------------------
void CFFGameMovement::AirMove( void )
{
	int			i;
	Vector		wishvel;
	float		fmove, smove;
	Vector		wishdir;
	float		wishspeed;
	Vector forward, right, up;

	CFFPlayer *pFFPlayer = ToFFPlayer( player );
	if( !pFFPlayer )
		return;

	AngleVectors (mv->m_vecViewAngles, &forward, &right, &up);  // Determine movement angles
	
	// Copy movement amounts
	fmove = mv->m_flForwardMove;
	smove = mv->m_flSideMove;
	
	// Zero out z components of movement vectors
	forward[2] = 0;
	right[2]   = 0;
	VectorNormalize(forward);  // Normalize remainder of vectors
	VectorNormalize(right);    // 

	for (i=0 ; i<2 ; i++)       // Determine x and y parts of velocity
		wishvel[i] = forward[i]*fmove + right[i]*smove;
	wishvel[2] = 0;             // Zero out z part of velocity

	VectorCopy (wishvel, wishdir);   // Determine maginitude of speed of move
	wishspeed = VectorNormalize(wishdir);

	//
	// clamp to server defined max speed
	//
	if ( wishspeed != 0 && (wishspeed > mv->m_flMaxSpeed))
	{
		VectorScale (wishvel, mv->m_flMaxSpeed/wishspeed, wishvel);
		wishspeed = mv->m_flMaxSpeed;
	}
	
	if (pFFPlayer->IsSliding())
	{
		float accel = OVERPRESSURE_SLIDE_AIRACCEL;
		if (OVERPRESSURE_SLIDE_WEARSOFF)
		{
			float dt = OVERPRESSURE_SLIDE_DURATION - ( pFFPlayer->m_flSlidingTime - gpGlobals->curtime );
			float percent = clamp(dt / OVERPRESSURE_SLIDE_DURATION, 0.0f, 1.0f);
			percent = Bias( percent, OVERPRESSURE_SLIDE_WEARSOFF_BIAS );
			accel = Lerp( percent, min(OVERPRESSURE_SLIDE_AIRACCEL,sv_airaccelerate.GetFloat()), max(OVERPRESSURE_SLIDE_AIRACCEL,sv_airaccelerate.GetFloat()) );
		}

		AirAccelerate ( wishdir, wishspeed, accel );
	}
	else
	{
		AirAccelerate( wishdir, wishspeed, sv_airaccelerate.GetFloat() );
	}

	// Add in any base velocity to the current velocity.
	VectorAdd(mv->m_vecVelocity, player->GetBaseVelocity(), mv->m_vecVelocity );

	TryPlayerMove();

	// Now pull the base velocity back out.   Base velocity is set if you are on a moving object, like a conveyor (or maybe another monster?)
	VectorSubtract( mv->m_vecVelocity, player->GetBaseVelocity(), mv->m_vecVelocity );
}

//-----------------------------------------------------------------------------
// Purpose: 
//-----------------------------------------------------------------------------
void CFFGameMovement::Friction( void )
{
	float	speed, newspeed, control;
	float	friction;
	float	drop;
	Vector newvel;

	CFFPlayer *pFFPlayer = ToFFPlayer( player );
	if( !pFFPlayer )
		return;
	
	// If we are in water jump cycle, don't apply friction
	if (player->m_flWaterJumpTime)
		return;

	// Calculate speed
	speed = VectorLength( mv->m_vecVelocity );
	
	// If too slow, return
	if (speed < 0.1f)
	{
		return;
	}

	drop = 0;

	// apply ground friction
	if (player->GetGroundEntity() != NULL)  // On an entity that is the ground
	{
		Vector start, stop;
		trace_t pm;

		//
		// NOTE: added a "1.0f" to the player minimum (bbox) value so that the 
		//       trace starts just inside of the bounding box, this make sure
		//       that we don't get any collision epsilon (on surface) errors.
		//		 The significance of the 16 below is this is how many units out front we are checking
		//		 to see if the player box would fall.  The 49 is the number of units down that is required
		//		 to be considered a fall.  49 is derived from 1 (added 1 from above) + 48 the max fall 
		//		 distance a player can fall and still jump back up.
		//
		//		 UNDONE: In some cases there are still problems here.  Specifically, no collision check is
		//		 done so 16 units in front of the player could be inside a volume or past a collision point.
		start[0] = stop[0] = mv->m_vecAbsOrigin[0] + (mv->m_vecVelocity[0]/speed)*16;
		start[1] = stop[1] = mv->m_vecAbsOrigin[1] + (mv->m_vecVelocity[1]/speed)*16;
		start[2] = mv->m_vecAbsOrigin[2] + ( GetPlayerMins()[2] + 1.0f );
		stop[2] = start[2] - 49;

		if ( g_bMovementOptimizations )
		{
			// We don't actually need this trace.
		}
		else
		{
			TracePlayerBBox( start, stop, PlayerSolidMask(), COLLISION_GROUP_PLAYER_MOVEMENT, pm ); 
		}

		if (pFFPlayer->IsSliding())
		{
			friction = OVERPRESSURE_SLIDE_FRICTION;
			if (OVERPRESSURE_SLIDE_WEARSOFF)
			{
				float dt = OVERPRESSURE_SLIDE_DURATION - ( pFFPlayer->m_flSlidingTime - gpGlobals->curtime );
				float percent = clamp(dt / OVERPRESSURE_SLIDE_DURATION, 0.0f, 1.0f);
				percent = Bias( percent, OVERPRESSURE_SLIDE_WEARSOFF_BIAS );
				friction = Lerp( percent, min(OVERPRESSURE_SLIDE_FRICTION,sv_friction.GetFloat()), max(OVERPRESSURE_SLIDE_FRICTION,sv_friction.GetFloat()) );
			}
		}
		else
			friction = sv_friction.GetFloat();

		// Grab friction value.
		friction *= pFFPlayer->GetFriction() * /*player->m_surfaceFriction*/ 1.0f;	// |-- Mirv: More TFC Feeling (tm) friction

		// Bleed off some speed, but if we have less than the bleed
		//  threshhold, bleed the theshold amount.
#ifdef _XBOX 
		if( player->m_Local.m_bDucked )
		{
			control = (speed < sv_stopspeed.GetFloat()) ? sv_stopspeed.GetFloat() : speed;
		}
		else
		{
			control = (speed < sv_stopspeed.GetFloat()) ? (sv_stopspeed.GetFloat() * 2.0f) : speed;
		}
#else
		control = (speed < sv_stopspeed.GetFloat()) ?
			sv_stopspeed.GetFloat() : speed;
#endif //_XBOX

		// Add the amount to the drop amount.
		drop += control*friction*gpGlobals->frametime;
	}

	// scale the velocity
	newspeed = speed - drop;
	if (newspeed < 0)
		newspeed = 0;

	// Determine proportion of old speed we are using.
	newspeed /= speed;

	// Adjust velocity according to proportion.
	newvel[0] = mv->m_vecVelocity[0] * newspeed;
	newvel[1] = mv->m_vecVelocity[1] * newspeed;
	newvel[2] = mv->m_vecVelocity[2] * newspeed;

	VectorCopy( newvel, mv->m_vecVelocity );
 	mv->m_outWishVel -= (1.f-newspeed) * mv->m_vecVelocity;
}

//-----------------------------------------------------------------------------
// Purpose: Allow spectators to move
//-----------------------------------------------------------------------------
bool CFFGameMovement::CanAccelerate()
{
	// Observers can accelerate
	if (player->IsObserver())
		return true;

	// Dead players don't accelerate.
	if (player->pl.deadflag)
		return false;

	// If waterjumping, don't accelerate
	if (player->m_flWaterJumpTime)
		return false;

	return true;
}

bool CFFGameMovement::IsRampSliding( CFFPlayer *pPlayer )
{
	if (pPlayer->GetGroundEntity() == NULL)  // Rampsliding occurs when normal ground detection fails
	{
		// Take the lateral velocity
		Vector vecVelocity = mv->m_vecVelocity * Vector(1.0f, 1.0f, 0.0f);
		float flHorizontalSpeed = vecVelocity.Length();

		if (flHorizontalSpeed > SV_TRIMPTRIGGERSPEED)
		{
			trace_t pm;

			Vector vecStart = mv->m_vecAbsOrigin;
			Vector vecStop = vecStart - Vector(0, 0, 0.1f);
			
			TracePlayerBBox(vecStart, vecStop, MASK_PLAYERSOLID, COLLISION_GROUP_PLAYER_MOVEMENT, pm); // but actually you are on the ground

			// Found the floor
			if(pm.fraction != 1.0f)
			{
				if (flHorizontalSpeed > 0)
					vecVelocity /= flHorizontalSpeed;

				float flDotProduct = DotProduct(vecVelocity, pm.plane.normal);
				if (flDotProduct < -0.15f) // On an upwards ramp
				{
					return true;
				}
			}
		}
		
	}

	return false;
}

//-----------------------------------------------------------------------------
// Purpose: Check player velocity & clamp if cloaked
//-----------------------------------------------------------------------------
void CFFGameMovement::CheckVelocity( void )
{
	// Let regular movement clamp us within movement limits
	BaseClass::CheckVelocity();

	// Clamp further only if we're cloaked
	
	CFFPlayer *pPlayer = ToFFPlayer( player );
	if( !pPlayer )
		return;

	pPlayer->SetRampsliding(IsRampSliding(pPlayer));

	if( !pPlayer->IsCloaked() )
		return;

	float flMaxCloakSpeed = SPY_MAXCLOAKSPEED;

	// Going over speed limit, need to clamp so we don't uncloak
	if( mv->m_vecVelocity.LengthSqr() > ( flMaxCloakSpeed * flMaxCloakSpeed ) )
	{
		mv->m_vecVelocity.x *= 0.5f;
		mv->m_vecVelocity.y *= 0.5f;
	}
}
// Expose our interface.
static CFFGameMovement g_GameMovement;
IGameMovement *g_pGameMovement = ( IGameMovement * )&g_GameMovement;

EXPOSE_SINGLE_INTERFACE_GLOBALVAR(CFFGameMovement, IGameMovement,INTERFACENAME_GAMEMOVEMENT, g_GameMovement );
