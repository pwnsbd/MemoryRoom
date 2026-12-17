// Fill out your copyright notice in the Description page of Project Settings.

#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "Layout/MemoryRoomClotheslineLayout.h"

namespace
{
	// Card sizes (border included) for a 36 cm long photo edge, from artist.md: 2 cm border on the
	// top and sides, 6 cm at the bottom.
	FVector2D MRClineTest_Landscape() { return FVector2D(36.0f + 4.0f, 24.0f + 8.0f); }
	FVector2D MRClineTest_Portrait() { return FVector2D(24.0f + 4.0f, 36.0f + 8.0f); }
	FVector2D MRClineTest_Square() { return FVector2D(32.0f + 4.0f, 32.0f + 8.0f); }

	void MRClineTest_Fill(int32 Count, bool bMixed, TArray<FVector2D>& Out)
	{
		Out.Reset();
		for (int32 Index = 0; Index < Count; ++Index)
		{
			if (!bMixed)
			{
				Out.Add(MRClineTest_Landscape());
				continue;
			}
			switch (Index % 3)
			{
			case 0: Out.Add(MRClineTest_Landscape()); break;
			case 1: Out.Add(MRClineTest_Portrait()); break;
			default: Out.Add(MRClineTest_Square()); break;
			}
		}
	}

	FVector MRClineTest_Corner(const FMemoryRoomClotheslinePrint& Print, float SignY, float SignZ)
	{
		return Print.Location + Print.Rotation.RotateVector(FVector(0.0f, SignY * Print.WidthCm * 0.5f, SignZ * Print.HeightCm * 0.5f));
	}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMRClineSagGrowsWithLoadTest, "MemoryRoom.Overnight.Clothesline.SagGrowsWithLoad",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FMRClineSagGrowsWithLoadTest::RunTest(const FString& Parameters)
{
	FMemoryRoomClotheslineLayout Layout;
	TestEqual(TEXT("4 posts make 3 spans"), Layout.GetSpanCount(), 3);

	// Spec: 18 cm empty, +2 cm per print on the span.
	float PreviousSag = -1.0f;
	for (const int32 Prints : { 0, 1, 2, 3, 4 })
	{
		TArray<FVector2D> Sizes;
		MRClineTest_Fill(Prints, false, Sizes);
		Layout.RebuildFromSizes(Sizes);

		const float Sag = Layout.GetSpanSagCm(0, 0);
		TestEqual(*FString::Printf(TEXT("sag with %d prints"), Prints), Sag, 18.0f + 2.0f * Prints, 0.001f);
		TestTrue(*FString::Printf(TEXT("sag grows with %d prints"), Prints), Sag > PreviousSag);
		PreviousSag = Sag;

		// The drawn rope really dips by that much below the straight chord at mid-span.
		FVector Start;
		FVector End;
		Layout.GetSpanEndpoints(0, Start, End);
		const FVector Mid = Layout.EvaluateRopePoint(0, 0, 0.5f);
		TestEqual(*FString::Printf(TEXT("mid-span dip with %d prints"), Prints), ((Start + End) * 0.5f).Z - Mid.Z, static_cast<double>(Sag), 0.01);
		// And it is level at the posts.
		TestTrue(TEXT("rope starts at the first post"), Layout.EvaluateRopePoint(0, 0, 0.0f).Equals(Start, 0.01f));
		TestTrue(TEXT("rope ends at the second post"), Layout.EvaluateRopePoint(0, 0, 1.0f).Equals(End, 0.01f));
	}
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMRClineMaxSag28Test, "MemoryRoom.Overnight.Clothesline.MaxSag28",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FMRClineMaxSag28Test::RunTest(const FString& Parameters)
{
	FMemoryRoomClotheslineLayout Layout;
	float LargestSag = 0.0f;
	for (int32 Prints = 0; Prints <= 60; ++Prints)
	{
		TArray<FVector2D> Sizes;
		MRClineTest_Fill(Prints, Prints % 2 == 1, Sizes);
		Layout.RebuildFromSizes(Sizes);

		for (int32 Page = 0; Page < FMath::Max(Layout.GetPageCount(), 1); ++Page)
		{
			for (int32 Span = 0; Span < Layout.GetSpanCount(); ++Span)
			{
				LargestSag = FMath::Max(LargestSag, Layout.GetSpanSagCm(Page, Span));

				FVector Start;
				FVector End;
				Layout.GetSpanEndpoints(Span, Start, End);
				TArray<FVector> Samples;
				Layout.GetRopeSamples(Page, Span, 24, Samples);
				TestEqual(TEXT("sample count is segments + 1"), Samples.Num(), 25);
				for (int32 SampleIndex = 0; SampleIndex < Samples.Num(); ++SampleIndex)
				{
					const float Alpha = static_cast<float>(SampleIndex) / 24.0f;
					const float Dip = FMath::Lerp(Start, End, Alpha).Z - Samples[SampleIndex].Z;
					if (Dip > 28.0f + 0.01f)
					{
						AddError(FString::Printf(TEXT("rope dips %.2f cm with %d prints, page %d span %d"), Dip, Prints, Page, Span));
						return false;
					}
				}
			}
		}
	}
	TestTrue(TEXT("sag never passes 28 cm"), LargestSag <= 28.0f + 0.001f);
	TestEqual(TEXT("a heavily loaded span does reach the 28 cm cap"), LargestSag, 28.0f, 0.001f);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMRClineNoOverlapTest, "MemoryRoom.Overnight.Clothesline.NoOverlap",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FMRClineNoOverlapTest::RunTest(const FString& Parameters)
{
	FMemoryRoomClotheslineLayout Layout;
	for (const bool bMixed : { false, true })
	{
		for (int32 Prints = 1; Prints <= 15; ++Prints)
		{
			TArray<FVector2D> Sizes;
			MRClineTest_Fill(Prints, bMixed, Sizes);
			Layout.RebuildFromSizes(Sizes);
			TestEqual(TEXT("every photo is placed"), Layout.Num(), Prints);

			for (int32 Index = 0; Index + 1 < Prints; ++Index)
			{
				const FMemoryRoomClotheslinePrint& A = Layout.GetPrint(Index);
				const FMemoryRoomClotheslinePrint& B = Layout.GetPrint(Index + 1);
				TestTrue(TEXT("pages fill in order"), B.Page >= A.Page);
				if (A.Page != B.Page || A.Span != B.Span)
				{
					continue;
				}

				// Project all four corners of each card onto the rope's chord: card A's extent must
				// end before card B's begins.
				FVector Start;
				FVector End;
				Layout.GetSpanEndpoints(A.Span, Start, End);
				const FVector Chord = (End - Start).GetSafeNormal();
				float MaxA = -BIG_NUMBER;
				float MinB = BIG_NUMBER;
				for (const float SignY : { -1.0f, 1.0f })
				{
					for (const float SignZ : { -1.0f, 1.0f })
					{
						MaxA = FMath::Max(MaxA, static_cast<float>(FVector::DotProduct(MRClineTest_Corner(A, SignY, SignZ), Chord)));
						MinB = FMath::Min(MinB, static_cast<float>(FVector::DotProduct(MRClineTest_Corner(B, SignY, SignZ), Chord)));
					}
				}
				TestTrue(*FString::Printf(TEXT("prints %d and %d do not overlap (%s, %d prints)"), Index, Index + 1,
					bMixed ? TEXT("mixed") : TEXT("landscape"), Prints), MaxA <= MinB + 0.01f);
			}
		}
	}

	// A page never holds more than 15 prints, however many photos there are.
	TArray<FVector2D> Many;
	MRClineTest_Fill(50, true, Many);
	Layout.RebuildFromSizes(Many);
	TestTrue(TEXT("50 photos need more than one page"), Layout.GetPageCount() > 1);
	for (int32 Page = 0; Page < Layout.GetPageCount(); ++Page)
	{
		int32 First;
		int32 Last;
		Layout.GetPhotoRangeOfPage(Page, First, Last);
		TestTrue(*FString::Printf(TEXT("page %d holds 1..15 prints"), Page), Last - First + 1 >= 1 && Last - First + 1 <= 15);
	}
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMRClinePegContact05cmTest, "MemoryRoom.Overnight.Clothesline.PegContact05cm",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FMRClinePegContact05cmTest::RunTest(const FString& Parameters)
{
	FMemoryRoomClotheslineLayout Layout;
	TArray<FVector2D> Sizes;
	MRClineTest_Fill(40, true, Sizes);
	Layout.RebuildFromSizes(Sizes);

	for (int32 Index = 0; Index < Layout.Num(); ++Index)
	{
		const FMemoryRoomClotheslinePrint& Print = Layout.GetPrint(Index);
		FVector Start;
		FVector End;
		Layout.GetSpanEndpoints(Print.Span, Start, End);
		const float Length = FVector::Dist(Start, End);

		// The rope curve at the print's place along the span, worked out from the span alone.
		const FVector OnRope = Layout.EvaluateRopePoint(Print.Page, Print.Span, Print.AlongCm / Length);
		const FVector PegPoint = Layout.GetPegPoint(Index);
		TestTrue(*FString::Printf(TEXT("peg point %d is on the rope"), Index), FVector::Dist(PegPoint, OnRope) <= 0.5f);

		// The middle of the print's top edge, taken from the transform the print returns to.
		const FTransform Home = Layout.GetHomeTransform(Index);
		const FVector TopEdgeCentre = Home.TransformPosition(FVector(0.0f, 0.0f, Print.HeightCm * 0.5f));
		const float Gap = FVector::Dist(TopEdgeCentre, PegPoint);
		TestTrue(*FString::Printf(TEXT("print %d top edge is %.3f cm from its peg point"), Index, Gap), Gap <= 0.5f);

		// The print hangs below its top edge and stays nearly upright.
		TestTrue(TEXT("print centre is below the rope"), Home.GetLocation().Z < PegPoint.Z);
		const FVector Up = Home.GetRotation().RotateVector(FVector::UpVector);
		TestTrue(TEXT("print is upright to within 5 degrees"), Up.Z > FMath::Cos(FMath::DegreesToRadians(5.0f)));
		const FVector Front = Home.GetRotation().RotateVector(FVector::ForwardVector);
		const FVector ToViewer = (FVector::ZeroVector - PegPoint).GetSafeNormal2D();
		TestTrue(TEXT("print faces the spawn point"), FVector::DotProduct(Front.GetSafeNormal2D(), ToViewer) > 0.99f);

		// Both pegs (18% and 82% of the width) sit on the rope too.
		for (const float Fraction : { 0.18f, 0.82f })
		{
			const FVector Peg = Layout.GetPegPointAtFraction(Index, Fraction);
			const FVector Chord = (End - Start).GetSafeNormal();
			const float Along = FVector::DotProduct(Peg - Start, Chord);
			const FVector Expected = Layout.EvaluateRopePoint(Print.Page, Print.Span, Along / Length);
			TestTrue(TEXT("side peg is on the rope"), FVector::Dist(Peg, Expected) <= 0.5f);
		}
	}
	return true;
}

#endif // WITH_DEV_AUTOMATION_TESTS
