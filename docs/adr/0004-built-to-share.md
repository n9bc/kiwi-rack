# Built for one user now, shareable later

It is built for one shack first, but written so it can be published later. Anything that reuses Lyra or WDSP code is therefore GPL-3.0-or-later from the start, and the Rack follows station etiquette from day one: at most one Kiwi Channel per Remote Receiver, a client name the Station can see, and no automatic reconnect around a Station's time limit.

Every powered-on Front End holds its Kiwi Channel for as long as the Rack is open, so the Rack is always ready to hear an Over. This is a deliberate choice of readiness over freeing channels when idle. If a Station's inactivity or session limit disconnects a Front End, the Rack does not reconnect to that Station; the Front End moves to a Stand-in instead.
A Powered Off Front End releases its Kiwi Channel at once.
