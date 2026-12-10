#include "STransformMathPanel.h"
#include "Styling/AppStyle.h"
#include "Widgets/Input/SButton.h"
#include "Widgets/Input/SCheckBox.h"
#include "Widgets/Input/SNumericEntryBox.h"
#include "Widgets/Layout/SBox.h"
#include "Widgets/SBoxPanel.h"
#include "Widgets/Text/STextBlock.h"

#define LOCTEXT_NAMESPACE "TransformMath"

namespace
{
	template <typename T>
	TSharedRef<SWidget> MakeRadio(const FText& Label, T& Var, T Value)
	{
		return SNew(SCheckBox)
			.Style(FAppStyle::Get(), "RadioButton")
			.IsChecked_Lambda([&Var, Value] { return Var == Value ? ECheckBoxState::Checked : ECheckBoxState::Unchecked; })
			.OnCheckStateChanged_Lambda([&Var, Value](ECheckBoxState S) { if (S == ECheckBoxState::Checked) { Var = Value; } })
			[ SNew(STextBlock).Text(Label) ];
	}
}

TSharedRef<SWidget> STransformMathPanel::MakeOpButton(const FText& Label, EMathOp Value) { return MakeRadio(Label, Op, Value); }
TSharedRef<SWidget> STransformMathPanel::MakeChannelButton(const FText& Label, ETransformChannel Value) { return MakeRadio(Label, Channel, Value); }

TSharedRef<SWidget> STransformMathPanel::MakeAxisBox(const FText& Label, int32 Index)
{
	return SNew(SHorizontalBox)
		+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center).Padding(0, 0, 4, 0)
		[
			SNew(SCheckBox)
			.IsChecked_Lambda([this, Index] { return bAxis[Index] ? ECheckBoxState::Checked : ECheckBoxState::Unchecked; })
			.OnCheckStateChanged_Lambda([this, Index](ECheckBoxState S) { bAxis[Index] = (S == ECheckBoxState::Checked); })
			[ SNew(STextBlock).Text(Label) ]
		]
		+ SHorizontalBox::Slot().FillWidth(1.f)
		[
			SNew(SNumericEntryBox<double>)
			.AllowSpin(false)
			.Value_Lambda([this, Index] { return TOptional<double>(Operand[Index]); })
			.OnValueCommitted_Lambda([this, Index](double V, ETextCommit::Type) { Operand[Index] = V; })
		];
}

void STransformMathPanel::Construct(const FArguments&)
{
	ChildSlot.Padding(8)
	[
		SNew(SVerticalBox)
		+ SVerticalBox::Slot().AutoHeight().Padding(0, 0, 0, 6)
		[ SNew(STextBlock).Text(LOCTEXT("Hint", "Applies <current> op <operand> to each selected object separately.")) ]
		+ SVerticalBox::Slot().AutoHeight().Padding(0, 2)
		[
			SNew(SHorizontalBox)
			+ SHorizontalBox::Slot().AutoWidth().Padding(0, 0, 12, 0)[ MakeChannelButton(LOCTEXT("Loc", "Location"), ETransformChannel::Location) ]
			+ SHorizontalBox::Slot().AutoWidth().Padding(0, 0, 12, 0)[ MakeChannelButton(LOCTEXT("Rot", "Rotation"), ETransformChannel::Rotation) ]
			+ SHorizontalBox::Slot().AutoWidth()[ MakeChannelButton(LOCTEXT("Scl", "Scale"), ETransformChannel::Scale) ]
		]
		+ SVerticalBox::Slot().AutoHeight().Padding(0, 2)
		[
			SNew(SHorizontalBox)
			+ SHorizontalBox::Slot().AutoWidth().Padding(0, 0, 12, 0)[ MakeOpButton(INVTEXT("+"), EMathOp::Add) ]
			+ SHorizontalBox::Slot().AutoWidth().Padding(0, 0, 12, 0)[ MakeOpButton(INVTEXT("-"), EMathOp::Subtract) ]
			+ SHorizontalBox::Slot().AutoWidth().Padding(0, 0, 12, 0)[ MakeOpButton(INVTEXT("*"), EMathOp::Multiply) ]
			+ SHorizontalBox::Slot().AutoWidth().Padding(0, 0, 12, 0)[ MakeOpButton(INVTEXT("/"), EMathOp::Divide) ]
			+ SHorizontalBox::Slot().AutoWidth()[ MakeOpButton(INVTEXT("%"), EMathOp::Modulo) ]
		]
		+ SVerticalBox::Slot().AutoHeight().Padding(0, 2)[ MakeAxisBox(INVTEXT("X"), 0) ]
		+ SVerticalBox::Slot().AutoHeight().Padding(0, 2)[ MakeAxisBox(INVTEXT("Y"), 1) ]
		+ SVerticalBox::Slot().AutoHeight().Padding(0, 2)[ MakeAxisBox(INVTEXT("Z"), 2) ]
		+ SVerticalBox::Slot().AutoHeight().Padding(0, 4)
		[
			SNew(SCheckBox)
			.IsChecked_Lambda([this] { return bWorld ? ECheckBoxState::Checked : ECheckBoxState::Unchecked; })
			.OnCheckStateChanged_Lambda([this](ECheckBoxState S) { bWorld = (S == ECheckBoxState::Checked); })
			[ SNew(STextBlock).Text(LOCTEXT("World", "World space (uncheck for relative/local)")) ]
		]
		+ SVerticalBox::Slot().AutoHeight().Padding(0, 6)
		[
			SNew(SButton).HAlign(HAlign_Center).Text(LOCTEXT("Apply", "Apply to Selection")).OnClicked(this, &STransformMathPanel::OnApply)
		]
		+ SVerticalBox::Slot().AutoHeight()
		[ SNew(STextBlock).Text_Lambda([this] { return Status; }) ]
	];
}

FReply STransformMathPanel::OnApply()
{
	const int32 N = FTransformMath::ApplyToSelection(Channel, Op, Operand, bAxis, bWorld);
	Status = FText::Format(LOCTEXT("Done", "Changed {0} object(s)."), N);
	return FReply::Handled();
}

#undef LOCTEXT_NAMESPACE
