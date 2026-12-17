// Fill out your copyright notice in the Description page of Project Settings.

#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "Layout/MemoryRoomAlbumLayout.h"

namespace
{
	// artist.md, Album Room: black card pages 32 x 28 cm (brief), 2.5 cm to the outer edges, 2.0 cm
	// to the spine, 4-7 photos per spread, jitter at most 1 cm.
	constexpr float MRAlbumTests_PageWidth = 32.0f;
	constexpr float MRAlbumTests_PageHeight = 28.0f;
	constexpr float MRAlbumTests_OuterMargin = 2.5f;
	constexpr float MRAlbumTests_GutterMargin = 2.0f;
	constexpr float MRAlbumTests_MaxJitter = 1.0f;
	constexpr float MRAlbumTests_Tolerance = 0.01f;

	// A mix of shapes (width / height) that repeats: landscape, portrait, square, wide, tall.
	float MRAlbumTests_AspectFor(int32 Index)
	{
		static const float Mix[] = { 1.5f, 0.6667f, 1.0f, 1.3333f, 0.75f, 2.0f, 0.5f, 1.7778f };
		return Mix[Index % UE_ARRAY_COUNT(Mix)];
	}

	void MRAlbumTests_Build(FMemoryRoomAlbumLayout& Layout, int32 Count)
	{
		TArray<float> Widths;
		TArray<float> Aspects;
		for (int32 Index = 0; Index < Count; ++Index)
		{
			Widths.Add(20.0f);
			Aspects.Add(MRAlbumTests_AspectFor(Index));
		}
		Layout.SetPhotoAspects(Aspects);
		Layout.Rebuild(Widths);
	}

	// The four corners of a print at Location/Rotation in book space, as page (U across, V up)
	// coordinates. The print's width runs along its local Y and its height along its local Z.
	void MRAlbumTests_Corners(const FVector& Location, const FQuat& Rotation, const FVector2D& Size, FVector2D OutCorners[4])
	{
		const float HalfW = 0.5f * Size.X;
		const float HalfH = 0.5f * Size.Y;
		const FVector Local[4] = {
			FVector(0.0f, -HalfW, -HalfH), FVector(0.0f, HalfW, -HalfH),
			FVector(0.0f, HalfW, HalfH), FVector(0.0f, -HalfW, HalfH) };
		for (int32 Corner = 0; Corner < 4; ++Corner)
		{
			const FVector Book = Location + Rotation.RotateVector(Local[Corner]);
			// Book X is up the page (V), book Y is across the spread (U).
			OutCorners[Corner] = FVector2D(Book.Y, Book.X);
		}
	}

	// True when every corner lies on one page inside the margins.
	bool MRAlbumTests_InsidePage(const FVector2D Corners[4], bool bRightPage, FString& OutWhy)
	{
		const float MinU = bRightPage ? MRAlbumTests_GutterMargin : -MRAlbumTests_PageWidth + MRAlbumTests_OuterMargin;
		const float MaxU = bRightPage ? MRAlbumTests_PageWidth - MRAlbumTests_OuterMargin : -MRAlbumTests_GutterMargin;
		const float MinV = -0.5f * MRAlbumTests_PageHeight + MRAlbumTests_OuterMargin;
		const float MaxV = 0.5f * MRAlbumTests_PageHeight - MRAlbumTests_OuterMargin;
		for (int32 Corner = 0; Corner < 4; ++Corner)
		{
			const FVector2D& C = Corners[Corner];
			if (C.X < MinU - MRAlbumTests_Tolerance || C.X > MaxU + MRAlbumTests_Tolerance
				|| C.Y < MinV - MRAlbumTests_Tolerance || C.Y > MaxV + MRAlbumTests_Tolerance)
			{
				OutWhy = FString::Printf(TEXT("corner (%.2f, %.2f) outside U [%.1f, %.1f] V [%.1f, %.1f]"),
					C.X, C.Y, MinU, MaxU, MinV, MaxV);
				return false;
			}
		}
		return true;
	}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMemoryRoomOvernightAlbumPacksAllTest, "MemoryRoom.Overnight.Album.PacksAll",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FMemoryRoomOvernightAlbumPacksAllTest::RunTest(const FString& Parameters)
{
	const int32 Counts[] = { 0, 1, 7, 100 };
	for (const int32 Count : Counts)
	{
		FMemoryRoomAlbumLayout Layout;
		MRAlbumTests_Build(Layout, Count);
		TestEqual(*FString::Printf(TEXT("%d photos: layout holds every photo"), Count), Layout.Num(), Count);

		if (Count == 0)
		{
			TestEqual(TEXT("0 photos: no spreads"), Layout.GetSpreadCount(), 0);
			int32 First = 0;
			int32 Last = 0;
			Layout.GetVisibleRange(0.0f, First, Last);
			TestTrue(TEXT("0 photos: nothing visible"), Last < First);
			continue;
		}

		// Spreads are contiguous runs of photos in order, and together they cover every photo once.
		int32 Covered = 0;
		for (int32 Spread = 0; Spread < Layout.GetSpreadCount(); ++Spread)
		{
			int32 First = 0;
			int32 Last = -1;
			Layout.GetSpreadPhotoRange(Spread, First, Last);
			const int32 OnSpread = Last - First + 1;
			TestEqual(*FString::Printf(TEXT("%d photos: spread %d starts where the last ended"), Count, Spread), First, Covered);
			if (Count >= 4)
			{
				TestTrue(*FString::Printf(TEXT("%d photos: spread %d holds 4-7 photos (got %d)"), Count, Spread, OnSpread),
					OnSpread >= 4 && OnSpread <= 7);
			}
			else
			{
				TestEqual(*FString::Printf(TEXT("%d photos: a small album is one spread"), Count), OnSpread, Count);
			}
			Covered += FMath::Max(OnSpread, 0);
		}
		TestEqual(*FString::Printf(TEXT("%d photos: spreads cover every photo"), Count), Covered, Count);

		// Each photo has exactly one slot: no two photos share a (spread, slot), and within a
		// spread the slots are filled in the template's order.
		TSet<int64> Used;
		int32 PreviousSpread = 0;
		int32 PreviousSlot = -1;
		for (int32 Index = 0; Index < Count; ++Index)
		{
			const FMemoryRoomAlbumPlacement* Placement = Layout.GetPlacement(Index);
			if (!TestNotNull(*FString::Printf(TEXT("%d photos: photo %d placed"), Count, Index), Placement))
			{
				continue;
			}
			const FMemoryRoomAlbumTemplate& Template = FMemoryRoomAlbumLayout::GetTemplate(Placement->Template);
			TestTrue(*FString::Printf(TEXT("%d photos: photo %d has a real slot"), Count, Index),
				Placement->Slot >= 0 && Placement->Slot < Template.NumSlots);
			TestEqual(*FString::Printf(TEXT("%d photos: photo %d spread lookup"), Count, Index),
				Layout.GetSpreadForPhoto(Index), Placement->Spread);
			TestEqual(*FString::Printf(TEXT("%d photos: photo %d uses its spread's template"), Count, Index),
				Placement->Template, Layout.GetTemplateForSpread(Placement->Spread));

			const int64 Key = (static_cast<int64>(Placement->Spread) << 32) | static_cast<int64>(Placement->Slot);
			TestFalse(*FString::Printf(TEXT("%d photos: photo %d's slot is its own"), Count, Index), Used.Contains(Key));
			Used.Add(Key);

			const bool bInOrder = (Placement->Spread == PreviousSpread && Placement->Slot > PreviousSlot)
				|| (Placement->Spread == PreviousSpread + 1);
			TestTrue(*FString::Printf(TEXT("%d photos: photo %d keeps the order"), Count, Index), bInOrder);
			PreviousSpread = Placement->Spread;
			PreviousSlot = Placement->Slot;
		}
	}
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMemoryRoomOvernightAlbumSpreadRangeOnlyTest, "MemoryRoom.Overnight.Album.SpreadRangeOnly",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FMemoryRoomOvernightAlbumSpreadRangeOnlyTest::RunTest(const FString& Parameters)
{
	FMemoryRoomAlbumLayout Layout;
	MRAlbumTests_Build(Layout, 100);
	const int32 Spreads = Layout.GetSpreadCount();
	TestTrue(TEXT("100 photos need at least 15 spreads of at most 7"), Spreads >= 15);

	float Min = 0.0f;
	float Max = 0.0f;
	Layout.GetScrollLimits(Min, Max);
	TestEqual(TEXT("scroll starts at spread 0"), Min, 0.0f);
	TestEqual(TEXT("scroll ends at the last spread"), Max, static_cast<float>(Spreads - 1));

	FMemoryRoomLayoutSlot Slot;
	for (int32 Spread = 0; Spread < Spreads; ++Spread)
	{
		int32 SpreadFirst = 0;
		int32 SpreadLast = -1;
		Layout.GetSpreadPhotoRange(Spread, SpreadFirst, SpreadLast);

		int32 First = 0;
		int32 Last = -1;
		Layout.GetVisibleRange(static_cast<float>(Spread), First, Last);
		TestEqual(*FString::Printf(TEXT("spread %d open: visible range starts at its first photo"), Spread), First, SpreadFirst);
		TestEqual(*FString::Printf(TEXT("spread %d open: visible range ends at its last photo"), Spread), Last, SpreadLast);

		for (int32 Index = 0; Index < Layout.Num(); ++Index)
		{
			const bool bOnSpread = Index >= SpreadFirst && Index <= SpreadLast;
			const bool bVisible = Layout.EvaluateSlot(Index, static_cast<float>(Spread), Slot);
			if (bVisible != bOnSpread)
			{
				AddError(FString::Printf(TEXT("spread %d open: photo %d visible=%d, expected %d"), Spread, Index, bVisible, bOnSpread));
			}
			if (bOnSpread && !Slot.bInteractive)
			{
				AddError(FString::Printf(TEXT("spread %d open: photo %d should be pickable"), Spread, Index));
			}
		}
	}

	// Mid-turn from spread 2 to 3: those two spreads only, nothing pickable.
	int32 First2 = 0, Last2 = -1, First3 = 0, Last3 = -1;
	Layout.GetSpreadPhotoRange(2, First2, Last2);
	Layout.GetSpreadPhotoRange(3, First3, Last3);
	int32 First = 0;
	int32 Last = -1;
	Layout.GetVisibleRange(2.5f, First, Last);
	TestEqual(TEXT("turning 2->3: range starts at spread 2"), First, First2);
	TestEqual(TEXT("turning 2->3: range ends at spread 3"), Last, Last3);
	for (int32 Index = 0; Index < Layout.Num(); ++Index)
	{
		const bool bExpected = Index >= First2 && Index <= Last3;
		const bool bVisible = Layout.EvaluateSlot(Index, 2.5f, Slot);
		if (bVisible != bExpected)
		{
			AddError(FString::Printf(TEXT("turning 2->3: photo %d visible=%d, expected %d"), Index, bVisible, bExpected));
		}
		if (bVisible && Slot.bInteractive)
		{
			AddError(FString::Printf(TEXT("turning 2->3: photo %d must not be pickable"), Index));
		}
	}

	// An open spread lays its photos at their homes.
	FTransform Home;
	TestTrue(TEXT("photo 0 has a home"), Layout.GetHomeLocal(0, Home));
	Layout.EvaluateSlot(0, 0.0f, Slot);
	TestTrue(TEXT("photo 0 rests at its home"), Slot.Location.Equals(Home.GetLocation(), 0.01f));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMemoryRoomOvernightAlbumTemplatesFitTest, "MemoryRoom.Overnight.Album.TemplatesFit",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FMemoryRoomOvernightAlbumTemplatesFitTest::RunTest(const FString& Parameters)
{
	const FMemoryRoomAlbumSettings Settings;
	TestEqual(TEXT("page width is the spec's 32 cm"), Settings.PageWidthCm, MRAlbumTests_PageWidth);
	TestEqual(TEXT("page height is the spec's 28 cm"), Settings.PageHeightCm, MRAlbumTests_PageHeight);
	TestEqual(TEXT("outer margin is the spec's 2.5 cm"), Settings.OuterMarginCm, MRAlbumTests_OuterMargin);
	TestEqual(TEXT("gutter margin is the spec's 2.0 cm"), Settings.GutterMarginCm, MRAlbumTests_GutterMargin);
	TestEqual(TEXT("eight templates"), FMemoryRoomAlbumLayout::GetTemplateCount(), 8);

	// Extreme shapes from 1:2 to 2:1 and a few between, each with many jitter draws.
	const float Aspects[] = { 0.5f, 0.6667f, 1.0f, 1.5f, 2.0f };
	constexpr int32 JitterDraws = 40;
	int32 Checked = 0;
	for (int32 TemplateIndex = 0; TemplateIndex < FMemoryRoomAlbumLayout::GetTemplateCount(); ++TemplateIndex)
	{
		const FMemoryRoomAlbumTemplate& Template = FMemoryRoomAlbumLayout::GetTemplate(TemplateIndex);
		TestTrue(*FString::Printf(TEXT("template %s holds 4-7 photos"), Template.Name),
			Template.NumSlots >= 4 && Template.NumSlots <= 7);
		int32 Heroes = 0;
		for (int32 SlotIndex = 0; SlotIndex < Template.NumSlots; ++SlotIndex)
		{
			Heroes += (Template.Slots[SlotIndex].Size == EMemoryRoomAlbumSlotSize::Hero) ? 1 : 0;
			for (const float Aspect : Aspects)
			{
				for (int32 Draw = 0; Draw < JitterDraws; ++Draw)
				{
					const FMemoryRoomAlbumPlacement P = FMemoryRoomAlbumLayout::ComputePlacement(Settings, TemplateIndex, SlotIndex, Aspect, Draw);
					FVector2D Corners[4];
					MRAlbumTests_Corners(P.LocalLocation, P.LocalRotation, P.Size, Corners);
					FString Why;
					if (!MRAlbumTests_InsidePage(Corners, P.NominalCentre.X >= 0.0f, Why))
					{
						AddError(FString::Printf(TEXT("%s slot %d aspect %.2f draw %d: %s"), Template.Name, SlotIndex, Aspect, Draw, *Why));
					}
					if (P.Size.X <= 1.0f || P.Size.Y <= 1.0f)
					{
						AddError(FString::Printf(TEXT("%s slot %d aspect %.2f: print collapsed (%.2f x %.2f)"), Template.Name, SlotIndex, Aspect, P.Size.X, P.Size.Y));
					}
					++Checked;
				}
			}
		}
		TestEqual(*FString::Printf(TEXT("template %s has one hero"), Template.Name), Heroes, 1);
	}
	TestTrue(TEXT("every template, slot, shape and draw was checked"), Checked > 0);

	// The same through the real pass: a whole album of extreme shapes, read back as slots.
	FMemoryRoomAlbumLayout Layout;
	TArray<float> Widths;
	TArray<float> Extreme;
	for (int32 Index = 0; Index < 120; ++Index)
	{
		Widths.Add(18.0f);
		Extreme.Add((Index % 3 == 0) ? 0.5f : ((Index % 3 == 1) ? 2.0f : 1.0f));
	}
	Layout.SetPhotoAspects(Extreme);
	Layout.Rebuild(Widths);
	FMemoryRoomLayoutSlot Slot;
	for (int32 Index = 0; Index < Layout.Num(); ++Index)
	{
		const FMemoryRoomAlbumPlacement* P = Layout.GetPlacement(Index);
		if (!P || !Layout.EvaluateSlot(Index, static_cast<float>(P->Spread), Slot))
		{
			AddError(FString::Printf(TEXT("album photo %d not laid out on its own spread"), Index));
			continue;
		}
		// The slot's scale turns the photo's 18 cm into the print width the layout chose.
		const FVector2D Size(18.0f * Slot.ScaleMultiplier, P->Size.Y);
		FVector2D Corners[4];
		MRAlbumTests_Corners(Slot.Location, Slot.Rotation.Quaternion(), Size, Corners);
		FString Why;
		if (!MRAlbumTests_InsidePage(Corners, P->NominalCentre.X >= 0.0f, Why))
		{
			AddError(FString::Printf(TEXT("album photo %d: %s"), Index, *Why));
		}
	}
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMemoryRoomOvernightAlbumJitter1cmTest, "MemoryRoom.Overnight.Album.Jitter1cm",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FMemoryRoomOvernightAlbumJitter1cmTest::RunTest(const FString& Parameters)
{
	FMemoryRoomAlbumLayout A;
	FMemoryRoomAlbumLayout B;
	MRAlbumTests_Build(A, 100);
	MRAlbumTests_Build(B, 100);

	// Asking for more jitter than the spec allows still gives at most 1 cm.
	FMemoryRoomAlbumLayout Greedy;
	Greedy.Settings.MaxJitterCm = 5.0f;
	MRAlbumTests_Build(Greedy, 100);

	float Largest = 0.0f;
	for (int32 Index = 0; Index < 100; ++Index)
	{
		const FMemoryRoomAlbumPlacement* PA = A.GetPlacement(Index);
		const FMemoryRoomAlbumPlacement* PB = B.GetPlacement(Index);
		const FMemoryRoomAlbumPlacement* PG = Greedy.GetPlacement(Index);
		if (!PA || !PB || !PG)
		{
			AddError(FString::Printf(TEXT("photo %d missing"), Index));
			continue;
		}

		const float Jitter = static_cast<float>(FVector2D::Distance(PA->Centre, PA->NominalCentre));
		Largest = FMath::Max(Largest, Jitter);
		if (Jitter > MRAlbumTests_MaxJitter + 1.0e-4f)
		{
			AddError(FString::Printf(TEXT("photo %d jitters %.3f cm, over 1 cm"), Index, Jitter));
		}
		const float GreedyJitter = static_cast<float>(FVector2D::Distance(PG->Centre, PG->NominalCentre));
		if (GreedyJitter > MRAlbumTests_MaxJitter + 1.0e-4f)
		{
			AddError(FString::Printf(TEXT("photo %d jitters %.3f cm with MaxJitterCm 5"), Index, GreedyJitter));
		}

		// Deterministic: a second album of the same photos looks exactly the same.
		const bool bSame = PA->Spread == PB->Spread && PA->Template == PB->Template && PA->Slot == PB->Slot
			&& PA->Centre.Equals(PB->Centre, 0.0f) && PA->Size.Equals(PB->Size, 0.0f) && PA->RollDegrees == PB->RollDegrees;
		if (!bSame)
		{
			AddError(FString::Printf(TEXT("photo %d differs between two identical builds"), Index));
		}

		// The nudged roll stays in its class's band: hero 0-2 degrees, others 3-7.
		const FMemoryRoomAlbumTemplate& Template = FMemoryRoomAlbumLayout::GetTemplate(PA->Template);
		const bool bHero = Template.Slots[PA->Slot].Size == EMemoryRoomAlbumSlotSize::Hero;
		const float Roll = FMath::Abs(PA->RollDegrees);
		if (bHero ? (Roll > 2.0f + 1.0e-4f) : (Roll < 3.0f - 1.0e-4f || Roll > 7.0f + 1.0e-4f))
		{
			AddError(FString::Printf(TEXT("photo %d roll %.2f outside its band"), Index, PA->RollDegrees));
		}
	}
	TestTrue(TEXT("the pages are not machine-perfect: some photo moves at least 0.3 cm"), Largest >= 0.3f);

	// Rebuilding the same layout object gives the same result too.
	const FVector2D Before = A.GetPlacement(42)->Centre;
	MRAlbumTests_Build(A, 100);
	TestTrue(TEXT("rebuild keeps photo 42 where it was"), A.GetPlacement(42)->Centre.Equals(Before, 0.0f));
	return true;
}

#endif // WITH_DEV_AUTOMATION_TESTS
