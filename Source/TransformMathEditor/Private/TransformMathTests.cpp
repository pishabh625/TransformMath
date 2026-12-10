#include "Misc/AutomationTest.h"
#include "TransformMathCore.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FTransformMathApplyTest, "TransformMath.Apply",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FTransformMathApplyTest::RunTest(const FString&)
{
	double R = 0;
	TestTrue("add", FTransformMath::Apply(EMathOp::Add, 5, 3, R) && R == 8);
	TestTrue("sub", FTransformMath::Apply(EMathOp::Subtract, 5, 3, R) && R == 2);
	TestTrue("mul", FTransformMath::Apply(EMathOp::Multiply, 5, 3, R) && R == 15);
	TestTrue("div", FTransformMath::Apply(EMathOp::Divide, 6, 3, R) && R == 2);
	TestTrue("mod", FTransformMath::Apply(EMathOp::Modulo, 370, 360, R) && R == 10);

	R = 42;
	TestFalse("div0 rejected", FTransformMath::Apply(EMathOp::Divide, 1, 0, R));
	TestFalse("mod0 rejected", FTransformMath::Apply(EMathOp::Modulo, 1, 0, R));
	TestEqual("div0 leaves output untouched", R, 42.0);
	TestTrue("set", FTransformMath::Apply(EMathOp::Set, 5, 3, R) && R == 3);

	EMathOp Op = EMathOp::Set;
	double V = 0;
	TestTrue("+5", FTransformMath::ParseInput("+5", true, Op, V) && Op == EMathOp::Add && V == 5);
	TestTrue("*2", FTransformMath::ParseInput(" *2 ", true, Op, V) && Op == EMathOp::Multiply && V == 2);
	TestTrue("/ 4", FTransformMath::ParseInput("/ 4", true, Op, V) && Op == EMathOp::Divide && V == 4);
	TestTrue("%360", FTransformMath::ParseInput("%360", true, Op, V) && Op == EMathOp::Modulo && V == 360);
	TestTrue("-3 differing = subtract", FTransformMath::ParseInput("-3", true, Op, V) && Op == EMathOp::Subtract && V == 3);
	TestTrue("-3 equal = set", FTransformMath::ParseInput("-3", false, Op, V) && Op == EMathOp::Set && V == -3);
	TestTrue("expr", FTransformMath::ParseInput("+2*3", true, Op, V) && Op == EMathOp::Add && V == 6);
	TestTrue("plain", FTransformMath::ParseInput("12.5", true, Op, V) && Op == EMathOp::Set && V == 12.5);
	TestFalse("empty", FTransformMath::ParseInput("  ", true, Op, V));
	TestFalse("bare op", FTransformMath::ParseInput("*", true, Op, V));
	TestFalse("garbage", FTransformMath::ParseInput("+abc", true, Op, V));
	return true;
}
