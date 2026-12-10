#include "TransformMathDetailsHook.h"
#include "TransformMathCore.h"
#include "ActorDetailsDelegates.h"
#include "Customizations/MobilityCustomization.h"
#include "DetailLayoutBuilder.h"
#include "DetailCategoryBuilder.h"
#include "DetailWidgetRow.h"
#include "IDetailPropertyRow.h"
#include "PropertyHandle.h"
#include "Editor.h"
#include "Engine/Light.h"
#include "Framework/MultiBox/MultiBoxBuilder.h"
#include "HAL/PlatformApplicationMisc.h"
#include "Misc/Parse.h"
#include "HAL/IConsoleManager.h"
#include "Math/UnitConversion.h"
#include "Styling/AppStyle.h"
#include "Widgets/Images/SImage.h"
#include "Widgets/Input/SCheckBox.h"
#include "Widgets/Input/SComboButton.h"
#include "Widgets/Input/NumericUnitTypeInterface.inl" // template definitions for TNumericUnitTypeInterface
#include "Widgets/Input/SNumericEntryBox.h"
#include "Widgets/Input/SRotatorInputBox.h"
#include "Widgets/Input/SVectorInputBox.h"
#include "Widgets/SBoxPanel.h"
#include "Widgets/Text/STextBlock.h"

#define LOCTEXT_NAMESPACE "TransformMath"

namespace
{
	FDelegateHandle ExtendHandle;
	bool bPreserveScaleRatio = false;

	TAutoConsoleVariable<bool> CVarReplace(TEXT("TransformMath.ReplaceNativeTransform"), true,
		TEXT("Hide the native actor Transform section and show the operator-aware one (+ - * / % per object)."));

	using FVec3Box = SNumericVectorInputBox<double, UE::Math::TVector<double>, 3>;
	using FRotBox = SNumericRotatorInputBox<double>;

	// Selection state for one channel, read once per frame no matter how many widgets ask.
	const FChannelState& CachedState(ETransformChannel Ch)
	{
		static uint64 Frame[3] = { MAX_uint64, MAX_uint64, MAX_uint64 };
		static FChannelState State[3];
		const int32 i = (int32)Ch;
		if (Frame[i] != GFrameCounter) { State[i] = FTransformMath::GetState(Ch); Frame[i] = GFrameCounter; }
		return State[i];
	}

	/** An operator typed into a box ("+5") is remembered here by the type interface and consumed by the commit handler. */
	struct FPendingOp
	{
		bool bValid = false;
		EMathOp Op = EMathOp::Set;
		double Operand = 0.0;
	};

	/** Wraps the native unit/number formatting; only intercepts text that starts with an operator. */
	template <typename Base>
	struct TOperatorInterface : Base
	{
		template <typename... Args>
		TOperatorInterface(TSharedRef<FPendingOp> InPending, TFunction<bool()> InValuesDiffer, Args&&... InArgs)
			: Base(Forward<Args>(InArgs)...), Pending(InPending), ValuesDiffer(MoveTemp(InValuesDiffer)) {}

		virtual TOptional<double> FromString(const FString& Text, const double& ExistingValue) override
		{
			Pending->bValid = false;
			EMathOp Op;
			double Operand;
			if (FTransformMath::ParseInput(Text, ValuesDiffer(), Op, Operand) && Op != EMathOp::Set)
			{
				Pending->bValid = true;
				Pending->Op = Op;
				Pending->Operand = Operand;
				return ExistingValue; // the commit handler applies the operator per object instead of this value
			}
			return Base::FromString(Text, ExistingValue);
		}

		TSharedRef<FPendingOp> Pending;
		TFunction<bool()> ValuesDiffer;
	};

	/** One axis of one channel: display value, commits, and slider drags. */
	struct FAxisController
	{
		ETransformChannel Channel;
		int32 Axis;
		TSharedRef<FPendingOp> Pending = MakeShared<FPendingOp>();
		bool bSliding = false;
		TOptional<double> StaleValue;

		TOptional<double> GetValue() const
		{
			const FChannelState& S = CachedState(Channel);
			return S.bCommon[Axis] ? TOptional<double>(S.Value[Axis]) : TOptional<double>();
		}

		void Apply(EMathOp Op, double Operand, bool bTransact) const
		{
			bool bAxis[3] = { false, false, false };
			bAxis[Axis] = true;
			FVector V = FVector::ZeroVector;
			V[Axis] = Operand;
			FTransformMath::ApplyToSelection(Channel, Op, V, bAxis, false, bTransact, Channel == ETransformChannel::Scale && bPreserveScaleRatio);
		}

		void OnChanged(double Value) const
		{
			if (bSliding) { Apply(EMathOp::Set, Value, false); }
		}

		void OnCommitted(double Value, ETextCommit::Type Commit)
		{
			const bool bTyped = Commit == ETextCommit::OnEnter || Commit == ETextCommit::OnUserMovedFocus;
			if (bSliding || Commit == ETextCommit::OnCleared) { Pending->bValid = false; return; }
			if (bTyped && Pending->bValid)
			{
				Apply(Pending->Op, Pending->Operand, true);
				StaleValue = Value; // the box keeps showing this pre-operator text until it loses focus
			}
			else
			{
				// Focus loss re-commits that untouched stale text; writing it would undo the operator.
				const bool bStale = Commit == ETextCommit::OnUserMovedFocus && StaleValue.IsSet() && FMath::IsNearlyEqual(*StaleValue, Value, 1e-4); // box text is rounded to 6 decimals
				StaleValue.Reset();
				if (!bStale) { Apply(EMathOp::Set, Value, true); }
			}
			Pending->bValid = false;
		}

		void OnBeginSlider()
		{
			bSliding = true;
			Pending->bValid = false;
			GEditor->BeginTransaction(TEXT(""), LOCTEXT("TransformMathSlider", "Transform Math"), nullptr);
		}

		void OnEndSlider(double)
		{
			bSliding = false;
			GEditor->EndTransaction();
		}
	};

	template <typename Base, typename... Args>
	TSharedRef<TOperatorInterface<Base>> MakeInterface(const FAxisController& Ctl, Args&&... InArgs)
	{
		const ETransformChannel Ch = Ctl.Channel;
		// One interface serves the whole row, so "values differ" means any axis differs.
		return MakeShared<TOperatorInterface<Base>>(Ctl.Pending, [Ch]
		{
			const FChannelState& S = CachedState(Ch);
			return !(S.bCommon[0] && S.bCommon[1] && S.bCommon[2]);
		}, Forward<Args>(InArgs)...);
	}

	const TCHAR* TypeHeading(ETransformChannel Ch)
	{
		return Ch == ETransformChannel::Location ? TEXT("Location Type") : Ch == ETransformChannel::Rotation ? TEXT("Rotation Type") : TEXT("Scale Type");
	}

	TSharedRef<SWidget> MakeNameWidget(ETransformChannel Ch, const FText& Label)
	{
		auto Combo = SNew(SComboButton)
			.ComboButtonStyle(&FAppStyle::Get().GetWidgetStyle<FComboButtonStyle>("SimpleComboButton"))
			.ButtonContent()[ SNew(STextBlock).Text(Label).Font(IDetailLayoutBuilder::GetDetailFont()) ]
			.OnGetMenuContent_Lambda([Ch]() -> TSharedRef<SWidget>
			{
				FMenuBuilder Menu(true, nullptr);
				Menu.BeginSection(NAME_None, FText::FromString(TypeHeading(Ch)));
				auto AddRadio = [&](const FText& Text, bool bAbsolute)
				{
					Menu.AddMenuEntry(Text, FText::GetEmpty(), FSlateIcon(),
						FUIAction(
							FExecuteAction::CreateLambda([Ch, bAbsolute] { FTransformMath::SetAbsolute(Ch, bAbsolute); }),
							FCanExecuteAction(),
							FIsActionChecked::CreateLambda([Ch, bAbsolute]
							{
								const FChannelState& S = CachedState(Ch);
								return bAbsolute ? (S.NumTargets > 0 && S.NumAbsolute == S.NumTargets) : S.NumAbsolute == 0;
							})),
						NAME_None, EUserInterfaceActionType::RadioButton);
				};
				AddRadio(LOCTEXT("Relative", "Relative"), false);
				AddRadio(LOCTEXT("World", "World"), true);
				Menu.EndSection();
				return Menu.MakeWidget();
			});

		TSharedRef<SHorizontalBox> Box = SNew(SHorizontalBox)
			+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center)[ Combo ];

		if (Ch == ETransformChannel::Scale)
		{
			Box->AddSlot().AutoWidth().VAlign(VAlign_Center).Padding(4, 0, 0, 0)
			[
				SNew(SCheckBox)
				.Style(&FAppStyle::Get().GetWidgetStyle<FCheckBoxStyle>("TransparentCheckBox"))
				.ToolTipText(LOCTEXT("Lock", "When locked, changing one scale axis scales the others by the same factor."))
				.IsChecked_Lambda([] { return bPreserveScaleRatio ? ECheckBoxState::Checked : ECheckBoxState::Unchecked; })
				.OnCheckStateChanged_Lambda([](ECheckBoxState S) { bPreserveScaleRatio = (S == ECheckBoxState::Checked); })
				[
					SNew(SImage)
					.Image_Lambda([] { return FAppStyle::GetBrush(bPreserveScaleRatio ? "Icons.Lock" : "Icons.Unlock"); })
					.ColorAndOpacity(FSlateColor::UseForeground())
				]
			];
		}
		return Box;
	}

	TSharedRef<SWidget> MakeValueWidget(ETransformChannel Ch)
	{
		TSharedRef<FAxisController> X = MakeShared<FAxisController>(FAxisController{ Ch, 0 });
		TSharedRef<FAxisController> Y = MakeShared<FAxisController>(FAxisController{ Ch, 1 });
		TSharedRef<FAxisController> Z = MakeShared<FAxisController>(FAxisController{ Ch, 2 });
		// The widgets take one type interface for all three boxes, so the row shares one pending-operator slot
		// (only one box is edited at a time, and every parse resets it).
		X->Pending = Y->Pending = Z->Pending;

		if (Ch == ETransformChannel::Rotation)
		{
			return SNew(FRotBox)
				.bColorAxisLabels(true).AllowSpin(true).Font(IDetailLayoutBuilder::GetDetailFont())
				.Roll_Lambda([X] { return X->GetValue(); }).Pitch_Lambda([Y] { return Y->GetValue(); }).Yaw_Lambda([Z] { return Z->GetValue(); })
				.TypeInterface(MakeInterface<TNumericUnitTypeInterface<double>>(*X, EUnit::Degrees))
				.OnRollChanged_Lambda([X](double V) { X->OnChanged(V); }).OnRollCommitted_Lambda([X](double V, ETextCommit::Type C) { X->OnCommitted(V, C); })
				.OnRollBeginSliderMovement_Lambda([X] { X->OnBeginSlider(); }).OnRollEndSliderMovement_Lambda([X](double V) { X->OnEndSlider(V); })
				.OnPitchChanged_Lambda([Y](double V) { Y->OnChanged(V); }).OnPitchCommitted_Lambda([Y](double V, ETextCommit::Type C) { Y->OnCommitted(V, C); })
				.OnPitchBeginSliderMovement_Lambda([Y] { Y->OnBeginSlider(); }).OnPitchEndSliderMovement_Lambda([Y](double V) { Y->OnEndSlider(V); })
				.OnYawChanged_Lambda([Z](double V) { Z->OnChanged(V); }).OnYawCommitted_Lambda([Z](double V, ETextCommit::Type C) { Z->OnCommitted(V, C); })
				.OnYawBeginSliderMovement_Lambda([Z] { Z->OnBeginSlider(); }).OnYawEndSliderMovement_Lambda([Z](double V) { Z->OnEndSlider(V); });
		}

		// One type interface per box: each keeps its own pending operator.
		auto Iface = [Ch](const FAxisController& C) -> TSharedRef<INumericTypeInterface<double>>
		{
			// Native shows plain numbers for location/scale (no "cm"); only rotation carries its unit.
			return MakeInterface<TDefaultNumericTypeInterface<double>>(C);
		};
		return SNew(FVec3Box)
			.bColorAxisLabels(true).AllowSpin(true).Font(IDetailLayoutBuilder::GetDetailFont())
			.X_Lambda([X] { return X->GetValue(); }).Y_Lambda([Y] { return Y->GetValue(); }).Z_Lambda([Z] { return Z->GetValue(); })
			.TypeInterface(Iface(*X))
			.OnXChanged_Lambda([X](double V) { X->OnChanged(V); }).OnXCommitted_Lambda([X](double V, ETextCommit::Type C) { X->OnCommitted(V, C); })
			.OnXBeginSliderMovement_Lambda([X] { X->OnBeginSlider(); }).OnXEndSliderMovement_Lambda([X](double V) { X->OnEndSlider(V); })
			.OnYChanged_Lambda([Y](double V) { Y->OnChanged(V); }).OnYCommitted_Lambda([Y](double V, ETextCommit::Type C) { Y->OnCommitted(V, C); })
			.OnYBeginSliderMovement_Lambda([Y] { Y->OnBeginSlider(); }).OnYEndSliderMovement_Lambda([Y](double V) { Y->OnEndSlider(V); })
			.OnZChanged_Lambda([Z](double V) { Z->OnChanged(V); }).OnZCommitted_Lambda([Z](double V, ETextCommit::Type C) { Z->OnCommitted(V, C); })
			.OnZBeginSliderMovement_Lambda([Z] { Z->OnBeginSlider(); }).OnZEndSliderMovement_Lambda([Z](double V) { Z->OnEndSlider(V); });
	}

	// Clipboard text uses the engine's own struct text format, so it round-trips with stock Transform rows.
	const TCHAR* const AxisNames[3][3] = { { TEXT("X="), TEXT("Y="), TEXT("Z=") }, { TEXT("Roll="), TEXT("Pitch="), TEXT("Yaw=") }, { TEXT("X="), TEXT("Y="), TEXT("Z=") } };

	FString CopyText(ETransformChannel Ch)
	{
		const FVector V = FTransformMath::GetState(Ch).Value;
		if (Ch == ETransformChannel::Rotation) { return FString::Printf(TEXT("(Pitch=%f,Yaw=%f,Roll=%f)"), V.Y, V.Z, V.X); }
		return FString::Printf(TEXT("(X=%f,Y=%f,Z=%f)"), V.X, V.Y, V.Z);
	}

	void PasteText(ETransformChannel Ch)
	{
		FString Text;
		FPlatformApplicationMisc::ClipboardPaste(Text);
		for (int32 Axis = 0; Axis < 3; ++Axis)
		{
			double Value;
			if (!FParse::Value(*Text, AxisNames[(int32)Ch][Axis], Value)) { continue; } // axes missing from the text are left alone
			bool bAxis[3] = { false, false, false };
			bAxis[Axis] = true;
			FVector V = FVector::ZeroVector;
			V[Axis] = Value;
			FTransformMath::ApplyToSelection(Ch, EMathOp::Set, V, bAxis, false);
		}
	}

	void MirrorScale(int32 Axis)
	{
		bool bAxis[3] = { false, false, false };
		bAxis[Axis] = true;
		FVector V = FVector::ZeroVector;
		V[Axis] = -1.0;
		FTransformMath::ApplyToSelection(ETransformChannel::Scale, EMathOp::Multiply, V, bAxis, false);
	}

	void AddRow(IDetailCategoryBuilder& Cat, ETransformChannel Ch, const FText& Name)
	{
		FDetailWidgetRow& Row = Cat.AddCustomRow(Name);
		Row.NameContent()[ MakeNameWidget(Ch, Name) ]
		.ValueContent().MinDesiredWidth(375.f).MaxDesiredWidth(375.f)[ MakeValueWidget(Ch) ]
		.OverrideResetToDefault(FResetToDefaultOverride::Create(
			TAttribute<bool>::CreateLambda([Ch] { const FChannelState& S = CachedState(Ch); return S.NumTargets > 0 && !S.bAllDefault; }),
			FSimpleDelegate::CreateLambda([Ch] { FTransformMath::ResetChannel(Ch); })))
		.CopyAction(FUIAction(FExecuteAction::CreateLambda([Ch] { FPlatformApplicationMisc::ClipboardCopy(*CopyText(Ch)); }),
			FCanExecuteAction::CreateLambda([Ch] { return CachedState(Ch).NumTargets > 0; })))
		.PasteAction(FUIAction(FExecuteAction::CreateLambda([Ch] { PasteText(Ch); }),
			FCanExecuteAction::CreateLambda([Ch] { return CachedState(Ch).NumTargets > 0; })));

		if (Ch == ETransformChannel::Scale)
		{
			static const TCHAR* const Labels[3] = { TEXT("Mirror X"), TEXT("Mirror Y"), TEXT("Mirror Z") };
			for (int32 Axis = 0; Axis < 3; ++Axis)
			{
				Row.AddCustomContextMenuAction(FUIAction(FExecuteAction::CreateLambda([Axis] { MirrorScale(Axis); })), FText::FromString(Labels[Axis]),
					LOCTEXT("MirrorTip", "Flip the sign of this scale axis on every selected object."));
			}
		}
	}

	void Extend(IDetailLayoutBuilder& Builder, const FGetSelectedActors& GetActors)
	{
		if (!CVarReplace.GetValueOnGameThread()) { return; }

		Builder.HideCategory("TransformCommon"); // FActorDetails::AddTransformCategory's internal name (found in the DLL strings; display name is "Transform")
		IDetailCategoryBuilder& Cat = Builder.EditCategory("TransformMath", LOCTEXT("Cat", "Transform"), ECategoryPriority::Transform);
		AddRow(Cat, ETransformChannel::Location, LOCTEXT("Loc", "Location"));
		AddRow(Cat, ETransformChannel::Rotation, LOCTEXT("Rot", "Rotation"));
		AddRow(Cat, ETransformChannel::Scale, LOCTEXT("Scl", "Scale"));

		// The native section also holds the Mobility row; hiding the category took it with it.
		bool bForLight = false;
		if (GetActors.IsBound()) { for (const TWeakObjectPtr<AActor>& A : GetActors.Execute()) { bForLight |= Cast<ALight>(A.Get()) != nullptr; } }
		TArray<UObject*> RootComps;
		if (GetActors.IsBound()) { for (const TWeakObjectPtr<AActor>& A : GetActors.Execute()) { if (A.IsValid() && A->GetRootComponent()) { RootComps.Add(A->GetRootComponent()); } } }
		TSharedPtr<IPropertyHandle> Mobility;
		if (RootComps.Num() > 0)
		{
			// Hidden helper row: only used to obtain a handle on the root components' Mobility property.
			if (IDetailPropertyRow* Row = Cat.AddExternalObjectProperty(RootComps, "Mobility"))
			{
				Mobility = Row->GetPropertyHandle();
				Row->Visibility(EVisibility::Collapsed);
			}
		}
		if (Mobility.IsValid() && Mobility->IsValidHandle())
		{
			// shortcut: no per-actor restricted mobility bits (native derives them from the selected actors), so all three buttons always show.
			Cat.AddCustomBuilder(MakeShared<FMobilityCustomization>(Mobility, 0, bForLight));
		}
	}
}

void TransformMathDetailsHook::Register() { ExtendHandle = OnExtendActorDetails.AddStatic(&Extend); }
void TransformMathDetailsHook::Unregister() { OnExtendActorDetails.Remove(ExtendHandle); }

#undef LOCTEXT_NAMESPACE
