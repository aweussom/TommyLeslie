/* SPDX-License-Identifier: AGPL-3.0-or-later
 * host.c - what whirl.c asks of the organ it comes from. Here the plug-in sets the rotor's fields itself: no configuration file, no MIDI table. */
#include "cfgParser.h"
#include "midi.h"

void useMIDIControlFunction (void* m, const char* name, void (*f) (void*, unsigned char), void* d) { (void) m; (void) name; (void) f; (void) d; }
void notifyControlChangeByName (void* m, const char* name, unsigned char v) { (void) m; (void) name; (void) v; }
int getConfigParameter_d (const char* name, ConfigContext* c, double* v) { (void) name; (void) c; (void) v; return 0; }
int getConfigParameter_ir (const char* name, ConfigContext* c, int* v, int lo, int hi) { (void) name; (void) c; (void) v; (void) lo; (void) hi; return 0; }
int getConfigParameter_i (const char* name, ConfigContext* c, int* v) { (void) name; (void) c; (void) v; return 0; }
int getConfigParameter_dr (const char* name, ConfigContext* c, double* v, double lo, double hi) { (void) name; (void) c; (void) v; (void) lo; (void) hi; return 0; }
