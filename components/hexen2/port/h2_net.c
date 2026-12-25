// SPDX-FileCopyrightText: 1996-1997 Id Software, Inc.
// SPDX-FileCopyrightText: 2026 Anne Jan Brouwer
// SPDX-License-Identifier: GPL-2.0-or-later
//
// The network drivers of Hexen II on the Tanmatsu: the loopback driver
// only, for the single player game (the client talks to the server in the
// same program). It takes the place of the engine's net_bsd.c, which also
// lists UDP.

#include "q_stdinc.h"
#include "arch_def.h"
#include "net_sys.h"
#include "quakedef.h"
#include "net_defs.h"

#include "net_loop.h"

net_driver_t net_drivers[] = {
    {"Loopback", false, Loop_Init, Loop_Listen, Loop_SearchForHosts, Loop_Connect, Loop_CheckNewConnections,
     Loop_GetMessage, Loop_SendMessage, Loop_SendUnreliableMessage, Loop_CanSendMessage,
     Loop_CanSendUnreliableMessage, Loop_Close, Loop_Shutdown},
};

const int net_numdrivers = Q_COUNTOF(net_drivers);

// No LAN driver. One empty place, because an array cannot have none.
net_landriver_t net_landrivers[1];

const int net_numlandrivers = 0;
