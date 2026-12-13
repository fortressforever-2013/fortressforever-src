//========= Copyright © 1996-2005, Valve Corporation, All rights reserved. ============//
//
// Purpose: 
//
// $NoKeywords: $
//
//=============================================================================//
/*

===== tf_client.cpp ========================================================

  HL2 client/server game specific stuff

*/

#include "cbase.h"
#include "player.h"
#include "basemultiplayerplayer.h"
#include "team.h"
#include "voice_gamemgr.h"
#include "gamerules.h"
#include "entitylist.h"
#include "physics.h"
#include "game.h"
#include "ai_network.h"
#include "ai_node.h"
#include "ai_hull.h"
#include "shake.h"
#include "player_resource.h"
#include "engine/IEngineSound.h"
#include "ff_player.h"
#include "ff_gamerules.h"
#include "ff_luacontext.h"
#include "tier0/vprof.h"
#include "ff_bot_temp.h"
#include "viewport_panel_names.h"
#include "ff_scriptman.h"

// memdbgon must be the last include file in a .cpp file!!!
#include "tier0/memdbgon.h"


extern CBaseEntity *FindPickerEntity( CBasePlayer *pPlayer );

extern bool			g_fGameOver;

void FinishClientPutInServer( CFFPlayer *pPlayer )
{
	pPlayer->m_flNextSpawnDelay = 0;

	pPlayer->InitialSpawn();
	pPlayer->Spawn();

	CFFLuaSC func( 1, pPlayer );
	func.CallFunction( "player_connected" );

	// --> Mirv: Various connectiong things
	
	// Bring up the MOTD in front of the team menu
/*	const ConVar *hostname = cvar->FindVar( "hostname" );
	const char *title = (hostname) ? hostname->GetString() : "MESSAGE OF THE DAY";

	// open info panel on client showing MOTD:
	KeyValues *data = new KeyValues("data");
	data->SetString( "title", title );		// info panel title
	data->SetString( "type", "1" );			// show userdata from stringtable entry
	data->SetString( "msg",	"motd" );		// use this stringtable entry
	
	pPlayer->ShowViewPortPanel( PANEL_INFO, true, data );

	data->deleteThis();*/

	// Invisible when we connect
	pPlayer->AddEffects( EF_NODRAW );
	
	// <-- Mirv: Various connectiong things

	char sName[128];
	Q_strncpy( sName, pPlayer->GetPlayerName(), sizeof( sName ) );
	
	// First parse the name and remove any %'s
	for ( char *pApersand = sName; pApersand != NULL && *pApersand != 0; pApersand++ )
	{
		// Replace it with a space
		if ( *pApersand == '%' )
				*pApersand = ' ';
	}

	// notify other clients of player joining the game
	UTIL_ClientPrintAll( HUD_PRINTNOTIFY, "#Game_connected", sName[0] != 0 ? sName : "<unconnected>" );
}

/*
===========
ClientPutInServer

called each time a player is spawned into the game
============
*/
void ClientPutInServer( edict_t *pEdict, const char *playername )
{
	// Allocate a CBaseTFPlayer for pev, and call spawn
	CFFPlayer *pPlayer = CFFPlayer::CreatePlayer( "player", pEdict );
	pPlayer->SetPlayerName( playername );
}


void ClientActive( edict_t *pEdict, bool bLoadGame )
{
	// Can't load games in CS!
	Assert( !bLoadGame );

	CFFPlayer *pPlayer = ToFFPlayer( CBaseEntity::Instance( pEdict ) );
	FinishClientPutInServer( pPlayer );
}


/*
===============
const char *GetGameDescription()

Returns the descriptive name of this .dll.  E.g., Half-Life, or Team Fortress 2
===============
*/
const char *GetGameDescription()
{
	if ( g_pGameRules ) // this function may be called before the world has spawned, and the game rules initialized
		return g_pGameRules->GetGameDescription();
	else
		return "Fortress Forever";
}


//-----------------------------------------------------------------------------
// Purpose: Precache game-specific models & sounds
//-----------------------------------------------------------------------------
void ClientGamePrecache( void )
{
	// Materials used by the client effects
	CBaseEntity::PrecacheModel( "sprites/white.vmt" );
	CBaseEntity::PrecacheModel( "sprites/physbeam.vmt" );
}


// called by ClientKill and DeadThink
void respawn( CBaseEntity *pEdict, bool fCopyCorpse )
{
	if (gpGlobals->coop || gpGlobals->deathmatch)
	{
		if ( fCopyCorpse )
		{
			// make a copy of the dead body for appearances sake
			ToBasePlayer( pEdict )->CreateCorpse();
		}

		// respawn player
		pEdict->Spawn();
	}
	else
	{       // restart the entire server
		engine->ServerCommand("reload\n");
	}
}

void GameStartFrame( void )
{
	VPROF( "GameStartFrame" );

	if ( g_pGameRules )
		g_pGameRules->Think();

	if ( g_fGameOver )
		return;

	gpGlobals->teamplay = !!teamplay.GetInt();
#ifdef _DEBUG
	Bot_RunAll();
#endif
}

//=========================================================
// instantiate the proper game rules object
//=========================================================
void InstallGameRules()
{
	CreateGameRulesObject( "CFFGameRules" );
}

/*
// Parse out % commands.
// return the number of command chars used, 1 or 2
inline int FF_ParsePercentCommand( edict_t *pEdict, const char *cCommand, char *pszText, int iDestLen )
{
	// Current % Commands:
	// %h = health
	// %a = armor
	// %c = class
	// %l = location
	// %d = disguised team class
	// %i = if you add this do it clientside to use the hud_crosshairinfo stuff so it's consistant
	// %sh - sentry health
	// %sa - sentry ammo
	// %sl - sentry location
	// %sv - sentry level

	// %dh - dispenser health
	// %da - dispenser ammo
	// %dl - dispenser location
	// %df - detpack fuse time

	CFFPlayer *pPlayer = ToFFPlayer( ( ( CBasePlayer* )CBaseEntity::Instance( pEdict ) ) );
	if ( !pPlayer )
		return false;

	switch ( cCommand[0] )
	{
	case 'h': case 'H':
	{
		if ( pPlayer->IsGassed() ) // Jiggles: Don't want players finding out their true health when gassed
			V_strncpy( pszText, "LOL", sizeof( pszText ) );

		else
			Q_snprintf( pszText, iDestLen, "%i", pPlayer->GetHealth() );

		return 1;
	}
	break;

	case 'a': case 'A':
	{
		if ( pPlayer->IsGassed() )  // Jiggles: Don't want players finding out their true armor when gassed
			V_strncpy( pszText, "LOL", sizeof( pszText ) );

		else
			Q_snprintf( pszText, iDestLen, "%i", pPlayer->GetArmor() );

		return 1;
	}
	break;

	case 'c': case 'C':
	{
		Q_snprintf( pszText, iDestLen, "%s", pPlayer->GetFFClassData().m_szPrintName );
		return 1;
	}
	break;

	case 'l': case 'L':
	{
		Q_snprintf( pszText, iDestLen, "%s", g_pGameRules->GetChatLocation( true, pPlayer ) );
		return 1;
	}
	break;

	case 'd': case 'D':
	{
		//////////////////////////////////////////////////////////////////////////
		// Dispenser info
		switch ( cCommand[1] )
		{
		case 'h': case 'H':
		{
			CFFDispenser *pDispenser = pPlayer->GetDispenser();
			if ( pDispenser )
			{
				if ( pDispenser->IsBuilt() )
					Q_snprintf( pszText, iDestLen, "%d", pDispenser->GetHealthPercent() );
				else
					Q_snprintf( pszText, iDestLen, "0");
			}
			return 2;
		}
		case 'a': case 'A':
		{
			CFFDispenser *pDispenser = pPlayer->GetDispenser();
			if ( pDispenser )
			{
				if ( pDispenser->IsBuilt() )
					Q_snprintf( pszText, iDestLen, "%d", (int)pDispenser->m_iAmmoPercent );
				else
					Q_snprintf( pszText, iDestLen, "0" );
			}
			return 2;
		}
		case 'l': case 'L':
		{
			CFFDispenser *pDispenser = pPlayer->GetDispenser();
			if (pDispenser)
				Q_snprintf( pszText, iDestLen, "%s", pDispenser->GetLocation() );

			return 2;
		}
		default:
			break;
		}
		//////////////////////////////////////////////////////////////////////////

		int iDisguiseClass = pPlayer->GetClassSlot();
		int iDisguiseTeam = pPlayer->GetTeamNumber();
		if ( pPlayer->IsDisguised() )
		{
			iDisguiseTeam = pPlayer->GetDisguisedTeam();
			iDisguiseClass = pPlayer->GetDisguisedClass();
		}

		const char* pClassName = "Spy";
		const char* pTeamName = "";

		const char COLOR_CHAR = '^';
		const bool bInColor = ( cCommand[1] == COLOR_CHAR );

		switch ( iDisguiseTeam )
		{
		case FF_TEAM_BLUE:
			pTeamName = bInColor ? "^1Blue" : "Blue";
			break;
		case FF_TEAM_RED:
			pTeamName = bInColor ? "^2Red" : "Red";
			break;
		case FF_TEAM_YELLOW:
			pTeamName = bInColor ? "^3Yellow" : "Yellow";
			break;
		case FF_TEAM_GREEN:
			pTeamName = bInColor ? "^4Green" : "Green";
			break;
		default:
			pTeamName = "LOL";
			break;
		}

		switch ( iDisguiseClass )
		{
		case 1: pClassName = "Scout"; break;
		case 2: pClassName = "Sniper"; break;
		case 3: pClassName = "Soldier"; break;
		case 4: pClassName = "Demoman"; break;
		case 5: pClassName = "Medic"; break;
		case 6: pClassName = "Hwguy"; break;
		case 7: pClassName = "Pyro"; break;
		case 8: pClassName = "Spy"; break;
		case 9: pClassName = "Engineer"; break;
		case 10: pClassName = "Civilian"; break;
		default: pClassName = "LOL"; break;
		}

		Q_snprintf( pszText, iDestLen, "%s %s", pTeamName, pClassName );
		return  1;
	}
	break;
	case 's': case 'S':
	{
		//////////////////////////////////////////////////////////////////////////
		switch ( cCommand[1] )
		{
		case 'h': case 'H':
		{
			CFFSentryGun *pSentry = pPlayer->GetSentryGun();
			if (pSentry)
			{
				if ( pSentry->IsBuilt() )
					Q_snprintf( pszText, iDestLen, "%d", pSentry->GetHealthPercent() );
				else
					Q_snprintf(  pszText, iDestLen, "0" );
			}
			return 2;
		}
		case 'a': case 'A':
		{
			CFFSentryGun *pSentry = pPlayer->GetSentryGun();
			if ( pSentry )
			{
				if ( pSentry->IsBuilt())
					Q_snprintf( pszText, iDestLen, "%d", (int)pSentry->m_iAmmoPercent );
				else
					Q_snprintf( pszText, iDestLen, "0");
			}
			return 2;
		}
		case 'v': case 'V':
		{
			CFFSentryGun *pSentry = pPlayer->GetSentryGun();
			if ( pSentry )
			{
				if ( pSentry->IsBuilt() )
					Q_snprintf( pszText, iDestLen, "%d", pSentry->GetLevel() );
				else
					Q_snprintf( pszText, iDestLen, "1" );
			}
			return 2;
		}
		case 'l': case 'L':
		{
			CFFSentryGun *pSentry = pPlayer->GetSentryGun();
			if (pSentry)
				Q_snprintf( pszText, iDestLen, "%s", pSentry->GetLocation() );

			return 2;
		}
		default:
			break;
		}
		//////////////////////////////////////////////////////////////////////////
		break;
	}

	case 'p': case 'P':
	{
		switch ( cCommand[1] )
		{
		case 'f': case 'F':
		{
			CFFDetpack *pDetpack = pPlayer->GetDetpack();
			if ( pDetpack )
			{
				if ( pDetpack->IsBuilt() )
					Q_snprintf( pszText, iDestLen, "%d", (int)( pDetpack->m_flDetonateTime - gpGlobals->curtime + 0.5f ) );
				else
				{
					float flBuildTimeLeft = pPlayer->GetBuildTime() - gpGlobals->curtime;
					Q_snprintf( pszText, iDestLen, "%d", (int)( pDetpack->m_iFuseTime + flBuildTimeLeft + 0.5f ) );
				}
			}
			else
				Q_snprintf(pszText, iDestLen, "-");

			return 2;
		}
		case 's': case 'S':
		{
			CFFDetpack *pDetpack = pPlayer->GetDetpack();
			if ( pDetpack )
				Q_snprintf( pszText, iDestLen, "%d", pDetpack->m_iFuseTime );
			else
				Q_snprintf( pszText, iDestLen, "-" );

			return 2;
		}
		case 'l': case 'L':
		{
			CFFDetpack *pDetpack = pPlayer->GetDetpack();
			if ( pDetpack )
				Q_snprintf( pszText, iDestLen, "%s", pDetpack->GetLocation() );

			return 2;
		}
		}
		break;
	}
	}

	return 0;
}


// BELOW IS COPYPASTED FROM STOCK CODE TO EASE UP THE MOVE TO TF2 SDK! --BreakinBenny
char * CheckChatText( CBasePlayer *pPlayer, char *text )
{
	char *p = text;

	// invalid if NULL or empty
	if ( !text || !text[0] )
		return NULL;

	int length = Q_strlen( text );

	// remove quotes (leading & trailing) if present
	if (*p == '"')
	{
		p++;
		length -=2;
		p[length] = 0;
	}

	// Josh:
	// Cheaters can send us whatever data they want through this channel
	// Let's validate they aren't trying to clear the chat.
	// If we detect any of these blacklisted characters (which players cannot type anyway.)
	// Let's just end the string here.
	static const char s_blacklist[] = {
	//	CLRF   LF    ESC
		'\r',  '\n', '\x1b'
	};

	int oldLength = length;
	for (int i = 0; i < length && oldLength == length; i++) {
		for (int j = 0; j < ARRAYSIZE(s_blacklist); j++) {
			if (p[i] == s_blacklist[j]) {
				p[i] = '\0';
				length = i;
			}
		}
	}

	// Josh:
	// If the whole string was garbage characters
	// Let's just not print anything.
	if ( !*p )
		return NULL;

	// cut off after 127 chars
	if ( length > 127 )
		text[127] = 0;

	GameRules()->CheckChatText( pPlayer, p );

	return p;
}


// HOST_SAY, modified for Fortress Forever
void FF_Host_Say( edict_t *pEdict, const CCommand &args, bool teamonly )
{
	CBasePlayer *client;
	int		j;
	char	*p;
	char	text[256];
	char    szTemp[256];
	const char *cpSay = "say";
	const char *cpSayTeam = "say_team";
	const char *pcmd = args[0];
	bool bSenderDead = false;

	// We can get a raw string now, without the "say " prepended
	if ( args.ArgC() == 0 )
		return;

	if ( !stricmp( pcmd, cpSay) || !stricmp( pcmd, cpSayTeam ) )
	{
		if ( args.ArgC() >= 2 )
		{
			p = (char *)args.ArgS();
		}
		else
		{
			// say with a blank message, nothing to do
			return;
		}
	}
	else  // Raw text, need to prepend argv[0]
	{
		if ( args.ArgC() >= 2 )
		{
			Q_snprintf( szTemp,sizeof(szTemp), "%s %s", ( char * )pcmd, (char *)args.ArgS() );
		}
		else
		{
			// Just a one word command, use the first word...sigh
			Q_snprintf( szTemp,sizeof(szTemp), "%s", ( char * )pcmd );
		}
		p = szTemp;
	}

	CBasePlayer *pPlayer = NULL;
	if ( pEdict )
	{
		pPlayer = ((CBasePlayer *)CBaseEntity::Instance( pEdict ));
		Assert( pPlayer );

		// make sure the text has valid content
		p = CheckChatText( pPlayer, p );
	}

	if ( !p )
		return;

	// Parse out % commands. Doing it here so it will
	// get sent out to clients correctly especially
	// if the location is a resource a resource string
	// since that localization is done client side in
	// ff_hud_chat.cpp

	// Current % Commands:
	// %h = health
	// %a = armor
	// %c = class
	// %l = location


	// Want to look in buf for any localized strings
	// and convert them to resource strings if possible
	char* pBeg = p;
	int iAdjust = 1;
	char szBuffer[4096], szText[4096];
	bool bAddChar = true;

	Q_strcpy(szBuffer, "\0");
	Q_strcpy(szText, "\0");
	int iPos = 0;

	while (pBeg[0])
	{
		iAdjust = 1;
		bAddChar = true;

		// Found a possible % command
		if ((pBeg[0] == '%') && pBeg[1])
		{
			// If there's stuff in our buffer, dump it first
			if (iPos)
			{
				// Copy buffer to text
				Q_strncat(szText, szBuffer, sizeof(szText));
				// Clear buffer
				Q_strncpy(szBuffer, "\0", sizeof(szBuffer));
				// Reset
				iPos = 0;
			}

			// Parse the % command and get what 
			// should be in its place
			char szTempText[1024 + 1] = { 0 };	// for location + \0
			int iChars = FF_ParsePercentCommand(pEdict, &pBeg[1], szTempText, 1025);
			if (iChars > 0)
			{
				// Add to text
				Q_strncat(szText, szTempText, sizeof(szText));

				// % commands are 2 characters long (for now)
				iAdjust = 1 + iChars;

				// Don't add char as per normal
				bAddChar = false;
			}
		}

		// Add this character to the buffer
		if (bAddChar)
		{
			// Add a character to our buffer
			char ch = pBeg[0];
			szBuffer[iPos++] = ch;
			if (iPos == 4096)
				szBuffer[--iPos] = '\0';
			else
				szBuffer[iPos] = '\0';
		}

		pBeg += iAdjust;
	}

	// If there's stuff in our buffer, dump it
	if (iPos)
	{
		// Copy buffer to text
		Q_strncat(szText, szBuffer, sizeof(szText));
		// Clear buffer
		Q_strncpy(szBuffer, "\0", sizeof(szBuffer));
		// Reset
		iPos = 0;
	}

	// Point p to our modified text
	p = szText;

	// Check again (will truncate if string too long)
	p = CheckChatText(pPlayer, p);

	if (!p )	
		return;

	if ( pEdict )
	{
		if ( !pPlayer->CanSpeak() )
			return;

		// See if the player wants to modify of check the text
		pPlayer->CheckChatText( p, 127 );	// though the buffer szTemp that p points to is 256, 
											// chat text is capped to 127 in CheckChatText above

		// make sure the text has valid content
		p = CheckChatText( pPlayer, p );

		if ( !p )
			return;

		Assert( strlen( pPlayer->GetPlayerName() ) > 0 );

		bSenderDead = ( pPlayer->m_lifeState != LIFE_ALIVE );
	}
	else
	{
		bSenderDead = false;
	}

	const char *pszFormat = NULL;
	const char *pszPrefix = NULL;
	const char *pszLocation = NULL;
	if ( g_pGameRules )
	{
		pszFormat = g_pGameRules->GetChatFormat( teamonly, pPlayer );
		pszPrefix = g_pGameRules->GetChatPrefix( teamonly, pPlayer );	
		pszLocation = g_pGameRules->GetChatLocation( teamonly, pPlayer );
	}

	const char *pszPlayerName = pPlayer ? pPlayer->GetPlayerName():"Console";

	// Mulch: don't do CS:S style locations
	Q_snprintf( text, sizeof(text), "%s: ", pszPlayerName );

	j = sizeof(text) - 2 - strlen(text);  // -2 for /n and null terminator
	if ( (int)strlen(p) > j )
		p[j] = 0;

	// normalize quotes
	char *temp = p;
	while (*temp != '\0')
	{
		if (*temp == 26)
			*temp = '"';

		temp++;
	}

	Q_strncat( text, p, sizeof( text ), COPY_ALL_CHARACTERS );
	Q_strncat( text, "\n", sizeof( text ), COPY_ALL_CHARACTERS );

	// if lua doesn't have a player_onchat function, always allow the message
	bool bMessageAllowed = true;

	// send to lua
	CFFLuaSC hContext(0);
	hContext.Push( pPlayer );
	hContext.Push( text );

	// let lua decide if the message should go through, if a player_onchat function exists
	if ( _scriptman.RunPredicates_LUA( NULL, &hContext, "player_onchat" ) )
	{
		bMessageAllowed = hContext.GetBool();
	}

	if ( bMessageAllowed )
	{
		client = NULL;
		for ( int i = 1; i <= gpGlobals->maxClients; i++ )
		{
			// loop through all players
			// Start with the first player.
			// This may return the world in single player if the client types something between levels or during spawn
			// so check it, or it will infinite loop

			client = ToBaseMultiplayerPlayer( UTIL_PlayerByIndex( i ) );
			if ( !client || !client->edict() )
				continue;

			if ( client->edict() == pEdict )
				continue;

			if ( !(client->IsNetClient()) )	// Not a client ? (should never be true)
				continue;

			if ( teamonly && g_pGameRules->PlayerCanHearChat( client, pPlayer ) != GR_TEAMMATE )
				continue;

			if ( pPlayer && !client->CanHearAndReadChatFrom( pPlayer ) )
				continue;

			if ( pPlayer && GetVoiceGameMgr() && GetVoiceGameMgr()->IsPlayerIgnoringPlayer( pPlayer->entindex(), i ) )
				continue;

			CSingleUserRecipientFilter user( client );
			user.MakeReliable();

			if ( pszFormat )
			{
				UTIL_SayText2Filter( user, pPlayer, true, pszFormat, pszPlayerName, p, pszLocation );
			}
			else
			{
				UTIL_SayTextFilter( user, text, pPlayer, true );
			}
		}

		if ( pPlayer )
		{
			// print to the sending client
			CSingleUserRecipientFilter user( pPlayer );
			user.MakeReliable();

			if ( pszFormat )
			{
				UTIL_SayText2Filter( user, pPlayer, true, pszFormat, pszPlayerName, p, pszLocation );
			}
			else
			{
				UTIL_SayTextFilter( user, text, pPlayer, true );
			}
		}

		// echo to server console
		// Adrian: Only do this if we're running a dedicated server since we already print to console on the client.
		if ( engine->IsDedicatedServer() )
			Msg( "%s", text );

		Assert( p );

		int userid = 0;
		const char *networkID = "Console";
		const char *playerName = "Console";
		const char *playerTeam = "Console";
		if ( pPlayer )
		{
			userid = pPlayer->GetUserID();
			networkID = pPlayer->GetNetworkIDString();
			playerName = pPlayer->GetPlayerName();
			CTeam *team = pPlayer->GetTeam();
			if ( team )
			{
				playerTeam = team->GetName();
			}
		}

		if ( teamonly )
			UTIL_LogPrintf( "\"%s<%i><%s><%s>\" say_team \"%s\"\n", playerName, userid, networkID, playerTeam, p );
		else
			UTIL_LogPrintf( "\"%s<%i><%s><%s>\" say \"%s\"\n", playerName, userid, networkID, playerTeam, p );

		IGameEvent * event = gameeventmanager->CreateEvent( "player_say", true );

		if ( event ) // will be null if there are no listeners!
		{
			event->SetInt("userid", userid );
			event->SetString("text", p );
			event->SetInt("priority", 1 );	// HLTV event priority, not transmitted
			gameeventmanager->FireEvent( event, true );
		}
	}
}
*/