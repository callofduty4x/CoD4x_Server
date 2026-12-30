/*
===========================================================================
    Copyright (C) 2010-2013  Ninja and TheKelm

    This file is part of CoD4X18-Server source code.

    CoD4X18-Server source code is free software: you can redistribute it and/or modify
    it under the terms of the GNU Affero General Public License as
    published by the Free Software Foundation, either version 3 of the
    License, or (at your option) any later version.

    CoD4X18-Server source code is distributed in the hope that it will be useful,
    but WITHOUT ANY WARRANTY; without even the implied warranty of
    MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
    GNU Affero General Public License for more details.

    You should have received a copy of the GNU Affero General Public License
    along with this program.  If not, see <http://www.gnu.org/licenses/>
===========================================================================
*/

/*
 * Server side sound alias registry.
 *
 * The dedicated server has no sound system, but it still needs to resolve
 * sound alias names: weapon files store snd_alias_list_t pointers which the
 * game code dereferences to register configstrings for turret loop sounds
 * (loopFireSound/loopFireSoundPlayer/stopFireSound/stopFireSoundPlayer) and
 * script functions like playloopsound()/soundexists().
 *
 * Without this registry Com_FindSoundAlias() always returns NULL and those
 * features silently do nothing.
 *
 * Aliases are collected from the soundaliases csv files (base game first,
 * then the mod directory so mod aliases override) and complemented by
 * fastfile sound assets at lookup time.
 */

#include "q_shared.h"
#include "qcommon.h"
#include "qcommon_mem.h"
#include "qcommon_io.h"
#include "filesystem.h"
#include "xassets.h"
#include "xassets/sounds.h"


static snd_alias_list_t *sv_sndAliases = NULL;
static int sv_sndAliasCount = 0;
static int sv_sndAliasAlloc = 0;


static void SV_AddSoundAlias(const char *name)
{
    char *nameCopy;

    if ( sv_sndAliasCount == sv_sndAliasAlloc )
    {
        int newAlloc = sv_sndAliasAlloc ? sv_sndAliasAlloc * 2 : 512;
        snd_alias_list_t *newList = Z_Malloc(newAlloc * sizeof(snd_alias_list_t));
        if ( sv_sndAliases )
        {
            Com_Memcpy(newList, sv_sndAliases, sv_sndAliasCount * sizeof(snd_alias_list_t));
            Z_Free(sv_sndAliases);
        }
        sv_sndAliases = newList;
        sv_sndAliasAlloc = newAlloc;
    }
    nameCopy = Z_Malloc(strlen(name) + 1);
    strcpy(nameCopy, name);
    sv_sndAliases[sv_sndAliasCount].aliasName = nameCopy;
    sv_sndAliases[sv_sndAliasCount].head = NULL;
    sv_sndAliases[sv_sndAliasCount].count = 0;
    sv_sndAliasCount++;
}

/*
 * Extract the alias names from one soundaliases csv file.
 * Only the first column (the alias name) is of interest on the server.
 */
static void SV_ParseSoundAliasFile(const char *data)
{
    const char *p = data;

    while ( *p )
    {
        const char *line = p;
        const char *end;
        char name[256];
        int len = 0;

        while ( *p && *p != '\n' )
            p++;
        end = p;
        if ( *p == '\n' )
            p++;

        while ( end > line && (end[-1] == '\r' || end[-1] == ' ' || end[-1] == '\t') )
            end--;
        if ( end == line )
            continue;

        while ( line < end && (*line == ' ' || *line == '\t') )
            line++;
        if ( line >= end )
            continue;
        if ( *line == '#' || *line == '/' )
            continue;

        if ( *line == '"' )
        {
            line++;
            while ( line < end && *line != '"' && len < (int)sizeof(name) - 1 )
                name[len++] = *line++;
        }
        else
        {
            while ( line < end && *line != ',' && *line != ' ' && *line != '\t' && len < (int)sizeof(name) - 1 )
                name[len++] = *line++;
        }
        name[len] = 0;

        if ( !len || !Q_stricmp(name, "name") )
            continue;   // empty field or csv header

        SV_AddSoundAlias(name);
    }
}

static void SV_LoadSoundAliasesFromDir(const char *dir)
{
    char listbuf[32768];
    char path[MAX_QPATH];
    const char *file;
    int count;
    int i;

    count = FS_GetFileList(dir, ".csv", 0, listbuf, sizeof(listbuf));

    for ( i = 0, file = listbuf; i < count; i++, file += strlen(file) + 1 )
    {
        fileHandle_t f;
        int len;
        char *buf;

        Com_sprintf(path, sizeof(path), "%s/%s", dir, file);
        len = FS_FOpenFileByMode(path, &f, FS_READ);
        if ( len <= 0 )
            continue;

        buf = Z_Malloc(len + 1);
        if ( FS_Read(buf, len, f) != len )
        {
            Z_Free(buf);
            FS_FCloseFile(f);
            continue;
        }
        FS_FCloseFile(f);

        SV_ParseSoundAliasFile(buf);
        Z_Free(buf);
    }
}

int Com_LoadSoundAliases(const char *bspName, const char *filter, signed int system)
{
    (void)bspName;
    (void)filter;
    (void)system;

    Com_UnloadSoundAliases(SASYS_GAME);

    SV_LoadSoundAliasesFromDir("soundaliases");

    if ( fs_gameDirVar && fs_gameDirVar->string[0] )
        SV_LoadSoundAliasesFromDir(va("%s/soundaliases", fs_gameDirVar->string));

    if ( sv_sndAliasCount )
        Com_Printf(CON_CHANNEL_SYSTEM, "Loaded %i sound aliases\n", sv_sndAliasCount);

    return sv_sndAliasCount;
}

void Com_UnloadSoundAliases(snd_alias_system_t type)
{
    int i;

    (void)type;

    for ( i = 0; i < sv_sndAliasCount; i++ )
        Z_Free((void *)sv_sndAliases[i].aliasName);
    if ( sv_sndAliases )
        Z_Free(sv_sndAliases);

    sv_sndAliases = NULL;
    sv_sndAliasCount = 0;
    sv_sndAliasAlloc = 0;
}

snd_alias_list_t* Com_FindSoundAlias(const char *name)
{
    int i;

    if ( !name || !*name )
        return NULL;

    /* Search from the end so aliases loaded later (mods) override earlier ones */
    for ( i = sv_sndAliasCount - 1; i >= 0; i-- )
    {
        if ( !Q_stricmp(sv_sndAliases[i].aliasName, name) )
            return &sv_sndAliases[i];
    }

    if ( useFastFile && useFastFile->boolean )
    {
        union XAssetHeader header = DB_FindXAssetHeader(ASSET_TYPE_SOUND, name, qfalse, 100);
        if ( header.sound )
            return header.sound;
    }

    return NULL;
}

union XAssetHeader* Com_TryFindSoundAlias(const char *name)
{
    return (union XAssetHeader*)Com_FindSoundAlias(name);
}
