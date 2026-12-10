#pragma once

#include "CoreMinimal.h"
#include "Widgets/SCompoundWidget.h"
#include "TransformMathCore.h"

class STransformMathPanel : public SCompoundWidget
{
public:
	SLATE_BEGIN_ARGS(STransformMathPanel) {}
	SLATE_END_ARGS()

	void Construct(const FArguments& InArgs);

private:
	TSharedRef<SWidget> MakeOpButton(const FText& Label, EMathOp Value);
	TSharedRef<SWidget> MakeChannelButton(const FText& Label, ETransformChannel Value);
	TSharedRef<SWidget> MakeAxisBox(const FText& Label, int32 Index);
	FReply OnApply();

	ETransformChannel Channel = ETransformChannel::Location;
	EMathOp Op = EMathOp::Add;
	FVector Operand = FVector::ZeroVector;
	bool bAxis[3] = { true, true, true };
	bool bWorld = true;
	FText Status;
};
