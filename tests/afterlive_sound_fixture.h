/*
===========================================================================
FnQL-game -- clean-room Quake Live compatible game modules.

This file is part of FnQL-game and is free software; you can redistribute
it and/or modify it under the terms of the GNU General Public License as
published by the Free Software Foundation; either version 2 of the License,
or (at your option) any later version.
===========================================================================
*/

/* The live Campgrounds test covers the mixer. These fixtures exercise the
 * server ability with a nonzero loop handle and validate its cue paths. */
int G_QCLoopIndex(const char *cue) {
	if (!cue || !strchr(cue, '/')) abort();
	return 1;
}

void G_QCAbilitySound(const gentity_t *source, const char *cue) {
	if (!source || !cue || !strchr(cue, '/')) abort();
}
