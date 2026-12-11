// SPDX-License-Identifier: GPL-3.0-or-later
/*
* This file is part of the Legends of Azeroth Pandaria Project. See THANKS file for Copyright information
*
* This program is free software; you can redistribute it and/or modify it
* under the terms of the GNU General Public License as published by the
* Free Software Foundation; either version 3 of the License, or (at your
* option) any later version.
*
* This program is distributed in the hope that it will be useful, but WITHOUT
* ANY WARRANTY; without even the implied warranty of MERCHANTABILITY or
* FITNESS FOR A PARTICULAR PURPOSE. See the GNU General Public License for
* more details.
*
* You should have received a copy of the GNU General Public License along
* with this program. If not, see <http://www.gnu.org/licenses/>.
*/
#include "Define.h"
#include <vector>
#include <string>

// Includes list
void AddSC_mod_hunter_pet_vendor();
void AddSC_mod_playerbots();
void AddSC_mod_rndbot_sync();
void AddSC_mod_selfservice();
void AddSC_mod_skip_dk_starting_area();
void AddSC_mod_skip_pandaren_starting_area();


#include "ModulesLoader.h"

/// Exposed in script modules to register all scripts to the ScriptMgr.
void AddModulesScripts()
{
    // Modules
        AddSC_mod_hunter_pet_vendor();
    AddSC_mod_playerbots();
    AddSC_mod_rndbot_sync();
    AddSC_mod_selfservice();
    AddSC_mod_skip_dk_starting_area();
    AddSC_mod_skip_pandaren_starting_area();

}
