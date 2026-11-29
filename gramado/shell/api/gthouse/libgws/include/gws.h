// gws.h 
// Gramado Window System (GWS)
// Master file for the client-side library. 
// The main goal for this routines is to send requests to the 
// display server, Gramland.
// 2020 -  Created by Fred Nora.

//
// == Definitions ===========================================
//

// Basic type definitions

#include "admin/gwsdefs.h"  // Definitions and types
#include "admin/version.h"
// The lingws protocol
#include "admin/protocol.h"

//
// == Base ===========================================
//

// Basic system components
// Connection support

//h:d.s
#include "base/screen.h"
#include "base/display.h"
#include "base/host.h"
// Network ports used by the socket routines
#include "base/ports.h"
// Part of the connection/communication support
#include "base/packet.h"
// Read and write from socket
#include "base/rw.h"
#include "base/connect.h"
// For asynch requests
#include "base/async.h" 

#include "base/grambase.h"

//
// == User ===========================================
//

// This is the part when we support
// the interaction with the user.

#include "user/vk.h"        // Virtual keys
#include "user/wm.h"        // Window messages
#include "user/wt.h"        // Window types
#include "user/colors.h"
#include "user/window.h"
#include "user/menu.h"
#include "user/events.h"
#include "user/gramuser.h"

//
// End
//

