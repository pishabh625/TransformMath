#include "TransformMathCore.h"
#include "Editor.h"
#include "Selection.h"
#include "ScopedTransaction.h"
#include "GameFramework/Actor.h"
#include "Components/SceneComponent.h"
#include "Math/BasicMathExpressionEvaluator.h"

#define LOCTEXT_NAMESPACE "TransformMath"

bool FTransformMath::Apply(EMathOp Op, double A, double B, double& Out)
{
	switch (Op)
	{
	case EMathOp::Add:      Out = A + B; return true;
	case EMathOp::Subtract: Out = A - B; return true;
	case EMathOp::Multiply: Out = A * B; return true;
	case EMathOp::Divide:   if (B == 0.0) { return false; } Out = A / B; return true;
	case EMathOp::Modulo:   if (B == 0.0) { return false; } Out = FMath::Fmod(A, B); return true;
	case EMathOp::Set:      Out = B; return true;
	}
	return false;
}

bool FTransformMath::ParseInput(const FString& InText, bool bValuesDiffer, EMathOp& OutOp, double& OutOperand)
{
	const FString Text = InText.TrimStartAndEnd();
	if (Text.IsEmpty()) { return false; }

	const TCHAR C = Text[0];
	EMathOp Op = EMathOp::Set;
	FString Body = Text;
	switch (C)
	{
	case '+': Op = EMathOp::Add; break;
	case '*': Op = EMathOp::Multiply; break;
	case '/': Op = EMathOp::Divide; break;
	case '%': Op = EMathOp::Modulo; break;
	case '-': if (bValuesDiffer) { Op = EMathOp::Subtract; } break;
	}
	if (Op != EMathOp::Set || (C == '-' && bValuesDiffer)) { Body = Text.Mid(1).TrimStart(); }
	if (Body.IsEmpty()) { return false; }

	static FBasicMathExpressionEvaluator Parser;
	TValueOrError<double, FExpressionError> R = Parser.Evaluate(*Body, 0.0);
	if (!R.IsValid()) { return false; }
	OutOp = Op;
	OutOperand = R.GetValue();
	return true;
}

namespace
{
	// Roll=X, Pitch=Y, Yaw=Z, matching the Details panel's rotation field order.
	FVector ToVec(const FRotator& R) { return FVector(R.Roll, R.Pitch, R.Yaw); }
	FRotator ToRot(const FVector& V) { return FRotator(V.Y, V.Z, V.X); }

	FVector ReadVec(const USceneComponent* Comp, ETransformChannel Channel, bool bWorld)
	{
		switch (Channel)
		{
		case ETransformChannel::Location: return bWorld ? Comp->GetComponentLocation() : Comp->GetRelativeLocation();
		case ETransformChannel::Rotation: return ToVec(bWorld ? Comp->GetComponentRotation() : Comp->GetRelativeRotation());
		default:                          return bWorld ? Comp->GetComponentScale() : Comp->GetRelativeScale3D();
		}
	}

	// Selected components win over selected actors (an actor's root component is its transform).
	void GatherTargets(TArray<USceneComponent*>& Out)
	{
		if (!GEditor) { return; }
		for (FSelectionIterator It(*GEditor->GetSelectedComponents()); It; ++It)
		{
			if (USceneComponent* C = Cast<USceneComponent>(*It)) { Out.Add(C); }
		}
		if (!Out.IsEmpty()) { return; }
		for (FSelectionIterator It(*GEditor->GetSelectedActors()); It; ++It)
		{
			if (AActor* A = Cast<AActor>(*It)) { if (USceneComponent* Root = A->GetRootComponent()) { Out.Add(Root); } }
		}
	}

	FVector DefaultVec(ETransformChannel Channel) { return Channel == ETransformChannel::Scale ? FVector::OneVector : FVector::ZeroVector; }

	bool ApplyToComponent(USceneComponent* Comp, ETransformChannel Channel, EMathOp Op, const FVector& Operand, const bool bAxis[3], bool bWorld, bool bPreserveRatio)
	{
		const FVector Cur = ReadVec(Comp, Channel, bWorld);

		FVector New = Cur;
		bool bChanged = false;
		int32 NumAxes = 0, LastAxis = 0;
		for (int32 i = 0; i < 3; ++i)
		{
			double Out;
			if (!bAxis[i]) { continue; }
			++NumAxes; LastAxis = i;
			if (!FTransformMath::Apply(Op, Cur[i], Operand[i], Out))
			{
				UE_LOG(LogTemp, Warning, TEXT("TransformMath: divide/modulo by zero on axis %d of %s, skipped."), i, *Comp->GetPathName());
				continue;
			}
			New[i] = Out;
			bChanged |= !FMath::IsNearlyEqual(Out, Cur[i], 1e-9); // skip no-op writes (dirtying, PostEditMove, empty undo steps)
		}
		if (bPreserveRatio && Channel == ETransformChannel::Scale && NumAxes == 1 && bChanged)
		{
			// Same per-object factor on the other axes (the native "lock" icon).
			const double Factor = Cur[LastAxis] != 0.0 ? New[LastAxis] / Cur[LastAxis] : 1.0;
			for (int32 i = 0; i < 3; ++i) { if (i != LastAxis) { New[i] = Cur[i] * Factor; } }
		}
		if (!bChanged) { return false; }

		Comp->Modify();
		switch (Channel)
		{
		case ETransformChannel::Location: bWorld ? Comp->SetWorldLocation(New) : Comp->SetRelativeLocation(New); break;
		case ETransformChannel::Rotation: bWorld ? Comp->SetWorldRotation(ToRot(New)) : Comp->SetRelativeRotation(ToRot(New)); break;
		default:                          bWorld ? Comp->SetWorldScale3D(New) : Comp->SetRelativeScale3D(New); break;
		}
		if (AActor* Owner = Comp->GetOwner()) { Owner->PostEditMove(true); }
		return true;
	}
}

FChannelState FTransformMath::GetState(ETransformChannel Channel)
{
	FChannelState S;
	TArray<USceneComponent*> Targets;
	GatherTargets(Targets);
	S.NumTargets = Targets.Num();
	if (Targets.IsEmpty()) { return S; }

	const FVector Def = DefaultVec(Channel);
	S.Value = ReadVec(Targets[0], Channel, false);
	for (int32 a = 0; a < 3; ++a) { S.bCommon[a] = true; }
	for (USceneComponent* C : Targets)
	{
		const FVector V = ReadVec(C, Channel, false);
		for (int32 a = 0; a < 3; ++a)
		{
			S.bCommon[a] &= FMath::IsNearlyEqual(V[a], S.Value[a], 0.0001);
			S.bAllDefault &= FMath::IsNearlyEqual(V[a], Def[a], 0.0001);
		}
		switch (Channel)
		{
		case ETransformChannel::Location: S.NumAbsolute += C->IsUsingAbsoluteLocation() ? 1 : 0; break;
		case ETransformChannel::Rotation: S.NumAbsolute += C->IsUsingAbsoluteRotation() ? 1 : 0; break;
		default:                          S.NumAbsolute += C->IsUsingAbsoluteScale() ? 1 : 0; break;
		}
	}
	return S;
}

void FTransformMath::ResetChannel(ETransformChannel Channel)
{
	const bool bAll[3] = { true, true, true };
	ApplyToSelection(Channel, EMathOp::Set, DefaultVec(Channel), bAll, false);
}

void FTransformMath::SetAbsolute(ETransformChannel Channel, bool bAbsolute)
{
	TArray<USceneComponent*> Targets;
	GatherTargets(Targets);
	if (Targets.IsEmpty()) { return; }

	const FScopedTransaction Transaction(LOCTEXT("TransformMathAbs", "Set Transform Type"));
	for (USceneComponent* C : Targets)
	{
		C->Modify();
		switch (Channel)
		{
		case ETransformChannel::Location: C->SetUsingAbsoluteLocation(bAbsolute); break;
		case ETransformChannel::Rotation: C->SetUsingAbsoluteRotation(bAbsolute); break;
		default:                          C->SetUsingAbsoluteScale(bAbsolute); break;
		}
		if (AActor* Owner = C->GetOwner()) { Owner->PostEditMove(true); }
	}
}

int32 FTransformMath::NumTargets()
{
	TArray<USceneComponent*> Targets;
	GatherTargets(Targets);
	return Targets.Num();
}

int32 FTransformMath::ApplyToSelection(ETransformChannel Channel, EMathOp Op, const FVector& Operand, const bool bAxis[3], bool bWorldSpace,
	bool bTransact, bool bPreserveScaleRatio)
{
	TArray<USceneComponent*> Targets;
	GatherTargets(Targets);
	if (Targets.IsEmpty()) { return 0; }

	// An empty transaction (nothing changed) is discarded by the editor, so no undo noise.
	const FScopedTransaction Transaction(LOCTEXT("TransformMathOp", "Transform Math"), bTransact);
	int32 Count = 0;
	for (USceneComponent* C : Targets)
	{
		Count += ApplyToComponent(C, Channel, Op, Operand, bAxis, bWorldSpace, bPreserveScaleRatio) ? 1 : 0;
	}
	GEditor->RedrawLevelEditingViewports();
	return Count;
}

#undef LOCTEXT_NAMESPACE
