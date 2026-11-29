/*
Copyright (C) 2001 StrmnNrmn

This program is free software; you can redistribute it and/or
modify it under the terms of the GNU General Public License
as published by the Free Software Foundation; either version 2
of the License, or (at your option) any later version.

This program is distributed in the hope that it will be useful,
but WITHOUT ANY WARRANTY; without even the implied warranty of
MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
GNU General Public License for more details.

You should have received a copy of the GNU General Public License
along with this program; if not, write to the Free Software
Foundation, Inc., 59 Temple Place - Suite 330, Boston, MA  02111-1307, USA.

*/

#ifndef CORE_R4300_H_
#define CORE_R4300_H_

#include "Core/R4300OpCode.h"
#include "Core/R4300Instruction.h"

void  R4300_SetSR( u32 new_value );

// Set by the recompiler when it emits double-precision code for FR=0 register pairs
extern bool gDynarecFR0DoublesCompiled;
extern bool gDynarecFPRPairsDisabled;
void R4300_ResetFPRState();

// Upper half of the 64-bit value in FPR 'reg' for the current Status.FR mode
u32 & R4300_FPRUpper( u32 reg );
// The 32 separately stored upper halves / swapped odd registers (for savestates)
u32 * R4300_FPRHiBank();

extern CPU_Instruction R4300Instruction[64];
extern CPU_Instruction R4300Cop1DInstruction[64];

inline CPU_Instruction	R4300_GetDInstructionHandler( OpCode op_code )
{
	return R4300Cop1DInstruction[ op_code.cop1_funct ];
}

CPU_Instruction	R4300_GetInstructionHandler( OpCode op_code );
bool			R4300_InstructionHandlerNeedsPC( OpCode op_code );
inline void			R4300_ExecuteInstruction( OpCode op_code )
{
	R4300Instruction[ op_code.op ]( op_code._u32 );
}

#endif // CORE_R4300_H_
