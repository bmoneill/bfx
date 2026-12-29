/**
 * @file interpret.h
 *
 * This file contains public definitions for the implementation of the Brainfuck-like language interpreter.
 */

#ifndef BFX_INTERPRET_H
#define BFX_INTERPRET_H

#include "bfx.h"

BFX_Error bfx_interpret(BFX*);
void      bfx_interpret_free(BFX*);

#endif
