
/*
 * OpenTyrian: A modern cross-platform port of Tyrian
 * Copyright (C) The OpenTyrian Development Team
 *
 * This program is free software; you can redistribute it and/or
 * modify it under the terms of the GNU General Public License
 * as published by the Free Software Foundation; either version 2
 * of the License, or (at your option) any later version.
 *
 * This program is distributed in the hope that it will be useful,
 * but WITHOUT ANY WARRANTY; without even the implied warranty of
 * MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE. See the
 * GNU General Public License for more details.
 *
 * You should have received a copy of the GNU General Public License
 * along with this program; if not, write to the Free Software
 * Foundation, Inc., 51 Franklin Street, Fifth Floor, Boston, MA  02110-1301, USA.
 */

#include "network.h"

bool isNetworkGame = false;
int network_delay = 2;

char *network_opponent_host = nullptr;

Uint16 network_player_port = 1333;
Uint16 network_opponent_port = 1333;

static char empty_string[] = "";

char *network_player_name = empty_string;
char *network_opponent_name = empty_string;

uint thisPlayerNum = 0;

JE_boolean haltGame = false;
JE_boolean moveOk = false;

JE_boolean pauseRequest = false;
JE_boolean skipLevelRequest = false;
JE_boolean helpRequest = false;
JE_boolean nortShipRequest = false;

JE_boolean yourInGameMenuRequest = false;
JE_boolean inGameMenuRequest = false;

void JE_clearSpecialRequests(void)
{
    pauseRequest = false;
    inGameMenuRequest = false;
    skipLevelRequest = false;
    helpRequest = false;
    nortShipRequest = false;
}
