/**
 **************************************************************************
 *  \file       general_macros.h
 *  \brief
 **************************************************************************
 */
#ifndef __GENERAL_MACROS_H__
#define __GENERAL_MACROS_H__

#include <stdbool.h>
#include <stdint.h>
#include <math.h>

// Find maximum value macro
#define MAX(valueA, valueB)     (((valueA) > (valueB)) ? (valueA) : (valueB))
// Find minimum value macro
#define MIN(valueA, valueB)     (((valueA) < (valueB)) ? (valueA) : (valueB))

// Value limit macro
#define LIMIT(value, valueMIN, valueMAX)  (((value) < (valueMIN)) ? (valueMIN) : (((value) > (valueMAX)) ? (valueMAX) : (value)))
#define IS_IN_RANGE(value, valueMIN, valueMAX)  ((value) < (valueMIN)) ? ( 0UL ) : (((value) > (valueMAX)) ? ( 0UL ) : (1UL))

#define IS_LOWER_OR_EQU(value, valueREF) ((value <= valueREF) ? ( 1U ) : ( 0U ))
#define IS_LOWER(value, valueREF) 		 ((value <  valueREF) ? ( 1U ) : ( 0U ))

#define IS_GREATER_OR_EQU(value, valueREF) ((value >= valueREF) ? ( 1U ) : ( 0U ))
#define IS_GREATER(value, valueREF) 	   ((value >  valueREF) ? ( 1U ) : ( 0U ))

#define SUBSTRACT_UINT(val_reduced, val_substact) (											\
														((val_reduced) >= (val_substact)) 	\
														? ((val_reduced) - (val_substact)) \
													    : (0) \
												   )

#define MAX_FLOAT(x_1, x_2)	( fmaxf((x_1), (x_2)) )

static inline uint32_t DERIVE_DIFF(t1, t2)
{
	if (t1 >= t2)
	{
		return (t1 - t2);
	}
	else
	{
		return (168000UL + 1UL + t1 - t2);
	}
}

#define SUM_OVERFLOW(arg_1, arg_2, overflow_val)	   (	\
														\
														(((arg_1) + (arg_2)) > (overflow_val)) \
														? (((arg_1) + (arg_2)) - (overflow_val) - 1) \
														: ((arg_1) + (arg_2))	\
														\
													)


#endif
