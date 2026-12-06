//========= Copyright © 1996-2005, Valve Corporation, All rights reserved. ============//
//
// Purpose: 
//
// $NoKeywords: $
//
//=============================================================================//
#include "cbase.h"
#include "hud.h"
#include "clientmode_ff.h"
#include "cdll_client_int.h"
#include "iinput.h"
#include "vgui/ISurface.h"
#include "vgui/IPanel.h"
#include <vgui_controls/AnimationController.h>
#include "ivmodemanager.h"
//#include "BuyMenu.h"
#include "filesystem.h"
#include "vgui/IVGui.h"
#include "hud_chat.h"
#include "view_shared.h"
#include "view.h"
#include "ivrenderview.h"
#include "model_types.h"
#include "iefx.h"
#include "dlight.h"
#include <imapoverview.h>
#include "text_message.h"
#include "panelmetaclassmgr.h"
#include "c_soundscape.h"
#include "engine/IEngineSound.h"
#include "c_te_legacytempents.h"
#include "physpropclientside.h"
#include "ff_gamerules.h"
#include "usermessages.h"
#include "filesystem.h"
#include "KeyValues.h"
#include "c_ff_player.h"
#include "valve_minmax_off.h"
#include <string>
#include "valve_minmax_on.h"
#include <ff_hud_menu.h>
#include "clientscoreboarddialog.h"

#include "ff_discordman.h"

// Bug #0000310: fov doesn't reset |-- Mulch
//ConVar default_fov( "default_fov", "90", FCVAR_NONE );
ConVar default_fov( "default_fov", "90", FCVAR_ARCHIVE, "Default FOV value", true, 80.0, true, 120.0 );
extern ConVar v_viewmodel_fov;

IClientMode *g_pClientMode = NULL;

extern CFFDiscordManager _discord;

// --------------------------------------------------------------------------------- //
// CFFModeManager.
// --------------------------------------------------------------------------------- //

class CFFModeManager : public IVModeManager
{
public:
	virtual void	Init();
	virtual void	SwitchMode( bool commander, bool force ) {}
	virtual void	LevelInit( const char *newmap );
	virtual void	LevelShutdown( void );
	virtual void	ActivateMouse( bool isactive ) {}
};

static CFFModeManager g_ModeManager;
IVModeManager *modemanager = ( IVModeManager * )&g_ModeManager;

// --------------------------------------------------------------------------------- //
// CFFModeManager implementation.
// --------------------------------------------------------------------------------- //

#define SCREEN_FILE		"scripts/vgui_screens.txt"
extern CFFDiscordManager _discord;

void CFFModeManager::Init()
{
	g_pClientMode = GetClientModeNormal();
	
	PanelMetaClassMgr()->LoadMetaClassDefinitionFile( SCREEN_FILE );
}

void CFFModeManager::LevelInit( const char *newmap )
{
	g_pClientMode->LevelInit( newmap );

	_discord.LevelInit( newmap );

	// Reset client timer to zero (otherwise it'll
	// be where we left off with the last round)
	if( FFGameRules() )
		FFGameRules()->SetRoundStart( 0.0f );
}

void CFFModeManager::LevelShutdown( void )
{
	g_pClientMode->LevelShutdown();
	_discord.Reset();
}

//-----------------------------------------------------------------------------
// Purpose: 
//-----------------------------------------------------------------------------
ClientModeFFNormal::ClientModeFFNormal()
{
}

//-----------------------------------------------------------------------------
// Purpose: If you don't know what a destructor is by now, you are probably going to get fired
//-----------------------------------------------------------------------------
ClientModeFFNormal::~ClientModeFFNormal()
{
}


void ClientModeFFNormal::InitViewport()
{
	m_pViewport = new FFViewport();
	m_pViewport->Start( gameuifuncs, gameeventmanager );
}

ClientModeFFNormal g_ClientModeNormal;

IClientMode *GetClientModeNormal()
{
	return &g_ClientModeNormal;
}


ClientModeFFNormal* GetClientModeFFNormal()
{
	Assert( dynamic_cast< ClientModeFFNormal* >( GetClientModeNormal() ) );

	return static_cast< ClientModeFFNormal* >( GetClientModeNormal() );
}

float ClientModeFFNormal::GetViewModelFOV( void )
{
	return v_viewmodel_fov.GetFloat();
}

int ClientModeFFNormal::GetDeathMessageStartHeight( void )
{
	return m_pViewport->GetDeathMessageStartHeight();
}

void ClientModeFFNormal::PostRenderVGui()
{
}

//-----------------------------------------------------------------------------
// Purpose: 
//-----------------------------------------------------------------------------
void ClientModeFFNormal::Init( void )
{
	gameeventmanager->AddListener( this, "ff_restartround", false );

	ClientModeShared::Init();
}

void ClientModeFFNormal::LevelShutdown( void )
{
	BaseClass::LevelShutdown();

	if( !engine->IsConnected() )
	{
		CLocalPlayerFilter filter;
		C_BaseEntity::EmitSound( filter, SOUND_FROM_LOCAL_PLAYER, "MenuMusic.Music" );
	}
}

//-----------------------------------------------------------------------------
// Purpose: Capture FF Specific events
//-----------------------------------------------------------------------------
void ClientModeFFNormal::FireGameEvent( IGameEvent *pEvent )
{
	const char *pszEventName = pEvent->GetName();

	if( Q_strcmp( "ff_restartround", pszEventName ) == 0 )
	{
		// Set up current round offset for client
		//float flCurtime = pEvent->GetFloat( "curtime" );

		// Recreate all client side physics props
		C_PhysPropClientside::RecreateAll();

		// Just tell engine to clear decals
		engine->ClientCmd( "r_cleardecals" );

		tempents->Clear();

		// Stop any looping sounds
		enginesound->StopAllSounds( true );

		Soundscape_OnStopAllSounds(); // Tell the soundscape system
	}

	BaseClass::FireGameEvent( pEvent );
}

int ClientModeFFNormal::KeyInput( int down, ButtonCode_t keynum, const char *pszCurrentBinding )
{
	BaseClass::KeyInput( down, keynum, pszCurrentBinding );

	return BaseClass::KeyInput( down, keynum, pszCurrentBinding );
}


extern int HudContextMenuInput( int down, int keynum, const char *pszCurrentBinding ); // |-- Mirv: For context menu

// Override mouse input and use HUD context menu with it
void HudContextMenuInput( float *x, float *y );	// |-- Mirv: Radial context menu

void ClientModeFFNormal::OverrideMouseInput( float *x, float *y )
{
	BaseClass::OverrideMouseInput( x, y );

	HudContextMenuInput( x, y );		// |-- Mirv: Feed into our menu
}


extern CHudContextMenu *g_pHudContextMenu;
extern CClientScoreBoardDialog *g_pScoreboard;

int ClientModeFFNormal::HudElementKeyInput( int down, ButtonCode_t keynum, const char *pszCurrentBinding )
{
	if ( g_pHudContextMenu )
	{
		if ( !g_pHudContextMenu->KeyInput( down, keynum, pszCurrentBinding ) )
			return 0;
	}

	if ( g_pScoreboard )
	{
		if ( !g_pScoreboard->KeyInput( down, keynum, pszCurrentBinding ) )
			return 0;
	}

	return BaseClass::HudElementKeyInput( down, keynum, pszCurrentBinding );
}