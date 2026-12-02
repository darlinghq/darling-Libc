/*
 * Copyright (C) 2026 Lubos Dolezel
 *
 * The system() of the interface from before the UNIX 2003 conformance change, which the i386 library exports
 * next to system$UNIX2003: plain system. Programs linked against the old interface import it. The compile
 * flags that select the old interface are set in CMakeLists.txt.
 */
#include "system.c"
