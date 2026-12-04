#ifdef EXTERN_G_CVAR
	#define G_CVAR( vmCvar, cvarName, defaultString, cvarFlags, modificationCount, trackChange, teamShader ) extern vmCvar_t vmCvar;
#endif

#ifdef DECLARE_G_CVAR
	#define G_CVAR( vmCvar, cvarName, defaultString, cvarFlags, modificationCount, trackChange, teamShader ) vmCvar_t vmCvar;
#endif

#ifdef G_CVAR_LIST
	#define G_CVAR( vmCvar, cvarName, defaultString, cvarFlags, modificationCount, trackChange, teamShader ) { & vmCvar, cvarName, defaultString, cvarFlags, modificationCount, trackChange, teamShader },
#endif

// don't override the cheat state set by the system
G_CVAR( g_cheats, "sv_cheats", "", 0, 0, qfalse, qfalse )

//G_CVAR( g_restarted, "g_restarted", "0", CVAR_ROM, 0, qfalse, qfalse )
G_CVAR( g_mapname, "mapname", "", CVAR_SERVERINFO | CVAR_ROM, 0, qfalse, qfalse )
G_CVAR( sv_fps, "sv_fps", "40", CVAR_ROM, 0, qfalse, qfalse )

// Opt-in AfterLive game rules. The server chooses classes at spawn.
G_CVAR( g_afterliveClasses, "g_afterliveClasses", "0", CVAR_LATCH, 0, qfalse, qfalse )
// Quake Champions modes, set by the qcffa/qctdm/qcduel factories: the QC
// arsenal and item spawns, and the champion choice (0 changes on respawn,
// 1 is fixed from the match start to the end of the map)
// Mode announcements are enabled at map start. Champion locking is server-side.
G_CVAR( g_qcMode, "g_qcMode", "", CVAR_GAMERULE | CVAR_LATCH, 0, qfalse, qfalse )
G_CVAR( g_qcChampionLock, "g_qcChampionLock", "", CVAR_GAMERULE, 0, qfalse, qfalse )
// Warpath (factory qcwarpath on Domination, g_warpath.c): the moving point,
// the Demon Rune half a lap ahead and kill points for the team
G_CVAR( g_warpath, "g_warpath", "", CVAR_GAMERULE | CVAR_LATCH, 0, qfalse, qfalse )
G_CVAR( g_warpathLapTime, "g_warpathLapTime", "150", CVAR_GAMERULE, 0, qfalse, qfalse )
G_CVAR( g_warpathRadius, "g_warpathRadius", "160", CVAR_GAMERULE | CVAR_LATCH, 0, qfalse, qfalse )
G_CVAR( g_warpathKillScore, "g_warpathKillScore", "1", CVAR_GAMERULE, 0, qfalse, qfalse )
G_CVAR( g_warpathDemonTime, "g_warpathDemonTime", "60", CVAR_GAMERULE, 0, qfalse, qfalse )
G_CVAR( g_warpathDemonHealth, "g_warpathDemonHealth", "300", CVAR_GAMERULE, 0, qfalse, qfalse )
G_CVAR( g_warpathDemonDamage, "g_warpathDemonDamage", "2", CVAR_GAMERULE, 0, qfalse, qfalse )
G_CVAR( g_warpathRuneRespawn, "g_warpathRuneRespawn", "30", CVAR_GAMERULE, 0, qfalse, qfalse )
// Domination rules (g_domination.c): kill points, 3-point cap, auto-points,
// capture radius and map pickups (qcdom factory)
G_CVAR( g_domKillScore, "g_domKillScore", "0", CVAR_GAMERULE, 0, qfalse, qfalse )
G_CVAR( g_domMaxPoints, "g_domMaxPoints", "0", CVAR_GAMERULE | CVAR_LATCH, 0, qfalse, qfalse )
G_CVAR( g_domAutoPoints, "g_domAutoPoints", "0", CVAR_GAMERULE | CVAR_LATCH, 0, qfalse, qfalse )
G_CVAR( g_domCaptureRadius, "g_domCaptureRadius", "0", CVAR_GAMERULE | CVAR_LATCH, 0, qfalse, qfalse )
G_CVAR( g_domItemPickups, "g_domItemPickups", "0", CVAR_GAMERULE | CVAR_LATCH, 0, qfalse, qfalse )

// latched vars
G_CVAR( g_gametype, "g_gametype", "0", CVAR_ROM | CVAR_LATCH | CVAR_SERVERINFO, 0, qfalse, qfalse )

G_CVAR( g_maxclients, "sv_maxclients", "8", CVAR_SERVERINFO | CVAR_LATCH | CVAR_ARCHIVE, 0, qfalse, qfalse ) // allow this many total, including spectators
G_CVAR( g_maxGameClients, "g_maxGameClients", "0", CVAR_LATCH | CVAR_ARCHIVE, 0, qfalse, qfalse ) // allow this many active

// change anytime vars
G_CVAR( g_dmflags, "dmflags", "0", CVAR_GAMERULE | CVAR_SERVERINFO, 0, qtrue, qfalse )
G_CVAR( g_fraglimit, "fraglimit", "50", CVAR_GAMERULE | CVAR_NORESTART | CVAR_SERVERINFO, 0, qtrue, qfalse )
G_CVAR( g_timelimit, "timelimit", "0", CVAR_GAMERULE | CVAR_NORESTART | CVAR_SERVERINFO, 0, qtrue, qfalse )
G_CVAR( g_capturelimit, "capturelimit", "8", CVAR_GAMERULE | CVAR_NORESTART | CVAR_SERVERINFO, 0, qtrue, qfalse )

G_CVAR( g_synchronousClients, "g_synchronousClients", "0", 0, 0, qfalse, qfalse )

G_CVAR( g_friendlyFire, "g_friendlyFire", "0", CVAR_GAMERULE, 0, qtrue, qfalse )

G_CVAR( g_teamForceBalance, "g_teamForceBalance", "1", CVAR_SERVERINFO | CVAR_ARCHIVE, 0, qfalse, qfalse )

G_CVAR( g_warmup, "g_warmup", "10", CVAR_ARCHIVE, 0, qtrue, qfalse )
G_CVAR( g_log, "g_log", "", CVAR_ARCHIVE, 0, qfalse, qfalse )
G_CVAR( g_logSync, "g_logSync", "0", CVAR_ARCHIVE, 0, qfalse, qfalse )

G_CVAR( g_password, "g_password", "", CVAR_USERINFO, 0, qfalse, qfalse )

G_CVAR( g_banIPs, "g_banIPs", "", CVAR_ARCHIVE, 0, qfalse, qfalse )
G_CVAR( g_filterBan, "g_filterBan", "1", CVAR_ARCHIVE, 0, qfalse, qfalse )

G_CVAR( g_needpass, "g_needpass", "0", CVAR_SERVERINFO | CVAR_ROM, 0, qfalse, qfalse )

G_CVAR( g_dedicated, "dedicated", "0", 0, 0, qfalse, qfalse )

G_CVAR( g_speed, "g_speed", "320", CVAR_GAMERULE, 0, qtrue, qfalse )
G_CVAR( g_gravity, "g_gravity", "800", CVAR_GAMERULE | CVAR_SERVERINFO, 0, qtrue, qfalse )
G_CVAR( g_knockback, "g_knockback", "1000", CVAR_GAMERULE, 0, qtrue, qfalse )
G_CVAR( g_quadDamageFactor, "g_quadDamageFactor", "3", CVAR_GAMERULE | CVAR_SERVERINFO, 0, qtrue, qfalse )
G_CVAR( g_weaponRespawn, "g_weaponRespawn", "5", CVAR_GAMERULE | CVAR_SERVERINFO, 0, qtrue, qfalse )
G_CVAR( g_weaponTeamRespawn, "g_weaponTeamRespawn", "30", 0, 0, qfalse, qfalse )
G_CVAR( g_forcerespawn, "g_forcerespawn", "20", 0, 0, qfalse, qfalse )
G_CVAR( g_inactivity, "g_inactivity", "0", 0, 0, qtrue, qfalse )
G_CVAR( g_debugMove, "g_debugMove", "0", 0, 0, qfalse, qfalse )
G_CVAR( g_debugDamage, "g_debugDamage", "0", 0, 0, qfalse, qfalse )
G_CVAR( g_debugAlloc, "g_debugAlloc", "0", 0, 0, qfalse, qfalse )
G_CVAR( g_motd, "g_motd", "", 0, 0, qfalse, qfalse )
G_CVAR( g_blood, "com_blood", "1", 0, 0, qfalse, qfalse )

G_CVAR( g_podiumDist, "g_podiumDist", "80", CVAR_GAMERULE, 0, qfalse, qfalse )
G_CVAR( g_podiumDrop, "g_podiumDrop", "70", CVAR_GAMERULE, 0, qfalse, qfalse )

G_CVAR( g_allowVote, "g_allowVote", "1", CVAR_ARCHIVE, 0, qfalse, qfalse )
G_CVAR( g_listEntity, "g_listEntity", "0", 0, 0, qfalse, qfalse )

G_CVAR( g_unlagged, "g_unlagged", "1", CVAR_ARCHIVE, 0, qfalse, qfalse )
G_CVAR( g_predictPVS, "g_predictPVS", "0", CVAR_ARCHIVE, 0, qfalse, qfalse )

#ifdef MISSIONPACK
G_CVAR( g_obeliskHealth, "g_obeliskHealth", "2500", CVAR_GAMERULE, 0, qfalse, qfalse )
G_CVAR( g_obeliskRegenPeriod, "g_obeliskRegenPeriod", "1", CVAR_GAMERULE, 0, qfalse, qfalse )
G_CVAR( g_obeliskRegenAmount, "g_obeliskRegenAmount", "15", CVAR_GAMERULE, 0, qfalse, qfalse )
G_CVAR( g_obeliskRespawnDelay, "g_obeliskRespawnDelay", "10", CVAR_GAMERULE, 0, qfalse, qfalse )

G_CVAR( g_cubeTimeout, "g_cubeTimeout", "30", CVAR_GAMERULE, 0, qfalse, qfalse )
G_CVAR( g_redteam, "g_redteam", "Stroggs", CVAR_ARCHIVE | CVAR_USERINFO, 0, qfalse, qtrue )
G_CVAR( g_blueteam, "g_blueteam", "Pagans", CVAR_ARCHIVE | CVAR_USERINFO, 0, qfalse, qtrue )
G_CVAR( g_singlePlayer, "ui_singlePlayerActive", "", 0, 0, qfalse, qfalse )

G_CVAR( g_enableDust, "g_enableDust", "0", 0, 0, qtrue, qfalse )
G_CVAR( g_enableBreath, "g_enableBreath", "0", 0, 0, qfalse, qfalse )
G_CVAR( g_proxMineTimeout, "g_proxMineTimeout", "20", CVAR_GAMERULE | CVAR_QL_FLAG_40000, 0, qfalse, qfalse )
#endif
G_CVAR( g_smoothClients, "g_smoothClients", "1", 0, 0, qfalse, qfalse )

G_CVAR( g_rotation, "g_rotation", "0", CVAR_ARCHIVE, 0, qfalse, qfalse )

#include "g_ql_cvars.h"

#undef G_CVAR
