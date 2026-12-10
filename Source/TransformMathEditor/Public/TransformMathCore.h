#pragma once

#include "CoreMinimal.h"

enum class ETransformChannel : uint8 { Location, Rotation, Scale };
enum class EMathOp : uint8 { Add, Subtract, Multiply, Divide, Modulo, Set };

/** What the selection looks like on one channel (relative values, Roll/Pitch/Yaw = X/Y/Z for rotation). */
struct FChannelState
{
	int32 NumTargets = 0;
	bool bCommon[3] = { false, false, false }; // every target has the same value on this axis
	FVector Value = FVector::ZeroVector;       // valid per axis where bCommon
	bool bAllDefault = true;                   // every target at default (loc/rot 0, scale 1)
	int32 NumAbsolute = 0;                     // targets using the "World"/absolute flag for this channel
};

/** Per-object transform arithmetic on the editor selection. */
struct TRANSFORMMATHEDITOR_API FTransformMath
{
	/** A op B. Returns false (and leaves Out untouched) for divide/modulo by zero. */
	static bool Apply(EMathOp Op, double A, double B, double& Out);

	/**
	 * Parses text typed in a transform field: "+5", "*2", "/4", "%360", "-3" or a plain number/expression ("1+2").
	 * A leading '-' means subtract only when bValuesDiffer (a plain negative number would be pointless on "Multiple Values").
	 * Set (plain number) is returned for anything without a leading operator.
	 */
	static bool ParseInput(const FString& Text, bool bValuesDiffer, EMathOp& OutOp, double& OutOperand);

	/** Reads the selection once (relative values). Cheap enough to call per frame for small selections. */
	static FChannelState GetState(ETransformChannel Channel);

	/** Number of selected objects that ApplyToSelection would touch. */
	static int32 NumTargets();

	/**
	 * Applies "current <Op> Operand" independently to every selected object, on the axes flagged in bAxis.
	 * Selected components win over selected actors. Returns the number of objects changed.
	 * bTransact=false lets a slider drag own one transaction. bPreserveScaleRatio (Scale, one axis) scales the other axes by the same per-object factor.
	 */
	static int32 ApplyToSelection(ETransformChannel Channel, EMathOp Op, const FVector& Operand, const bool bAxis[3], bool bWorldSpace,
		bool bTransact = true, bool bPreserveScaleRatio = false);

	/** Sets the channel back to its default on every selected object (one undo step). */
	static void ResetChannel(ETransformChannel Channel);

	/** Toggles the component's "use absolute (world) location/rotation/scale" flag on every selected object (one undo step). */
	static void SetAbsolute(ETransformChannel Channel, bool bAbsolute);
};
