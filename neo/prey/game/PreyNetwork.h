/*
===========================================================================

Doom 3 GPL Source Code
Copyright (C) 1999-2011 id Software LLC, a ZeniMax Media company.

This file is part of the Doom 3 GPL Source Code ("Doom 3 Source Code").

Doom 3 Source Code is free software: you can redistribute it and/or modify
it under the terms of the GNU General Public License as published by
the Free Software Foundation, either version 3 of the License, or
(at your option) any later version.

Doom 3 Source Code is distributed in the hope that it will be useful,
but WITHOUT ANY WARRANTY; without even the implied warranty of
MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
GNU General Public License for more details.

You should have received a copy of the GNU General Public License
along with Doom 3 Source Code.  If not, see <http://www.gnu.org/licenses/>.

In addition, the Doom 3 Source Code is also subject to certain additional terms. You should have received a copy of these additional terms immediately following the terms and conditions of the GNU General Public License which accompanied the Doom 3 Source Code.  If not, please request a copy in writing from id Software at the address below.

If you have questions concerning this license or the applicable additional terms, you may contact in writing id Software LLC, c/o ZeniMax Media Inc., Suite 120, Rockville, Maryland 20850 USA.

===========================================================================
*/

#ifndef __PREY_NETWORK_H__
#define __PREY_NETWORK_H__

/*
===============================================================================

	Stand-in for the dhewm3 idNetworkSystem calls the Prey game makes. The BFG
	engine has no such interface: reliable game messages go through the session
	lobby with an explicit message type, so this shim peels the type byte Prey
	writes first and forwards the rest.

===============================================================================
*/

class idPreyNetworkShim {
public:
	void	ServerSendReliableMessage( int clientNum, const idBitMsg &msg );			// clientNum -1: everyone
	void	ServerSendReliableMessageExcluding( int excludeClient, const idBitMsg &msg );
	void	ClientSendReliableMessage( const idBitMsg &msg );
	int		ServerGetClientPing( int clientNum );
	int		ServerGetClientTimeSinceLastPacket( int clientNum );
	int		ClientGetTimeSinceLastPacket();
};

extern idPreyNetworkShim *		networkSystem;

#endif /* !__PREY_NETWORK_H__ */
