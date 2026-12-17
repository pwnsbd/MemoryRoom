// Fill out your copyright notice in the Description page of Project Settings.

#include "Layout/MemoryRoomClotheslineLayout.h"

namespace
{
	// Deterministic value in -1..1 from an integer, so a print hangs the same way every time.
	float MRCline_Hash(uint32 Value)
	{
		Value ^= Value >> 16;
		Value *= 0x7feb352du;
		Value ^= Value >> 15;
		Value *= 0x846ca68bu;
		Value ^= Value >> 16;
		return (static_cast<float>(Value & 0xFFFFFFu) / static_cast<float>(0x1000000u)) * 2.0f - 1.0f;
	}

	const FMemoryRoomClotheslinePrint MRCline_EmptyPrint;
}

FMemoryRoomClotheslineLayout::FMemoryRoomClotheslineLayout()
{
	BuildCrescentPosts(Settings, Posts);
	SpanCount = FMath::Max(Posts.Num() - 1, 0);
}

void FMemoryRoomClotheslineLayout::SetPosts(const TArray<FVector>& InPosts)
{
	Posts = InPosts;
	SpanCount = FMath::Max(Posts.Num() - 1, 0);
}

void FMemoryRoomClotheslineLayout::BuildCrescentPosts(const FMemoryRoomClotheslineSettings& InSettings, TArray<FVector>& OutPosts)
{
	OutPosts.Reset();
	const int32 Count = FMath::Max(InSettings.PostCount, 0);
	for (int32 Index = 0; Index < Count; ++Index)
	{
		const float Alpha = Count > 1 ? static_cast<float>(Index) / static_cast<float>(Count - 1) : 0.5f;
		const float AngleRad = FMath::DegreesToRadians((Alpha - 0.5f) * InSettings.CrescentArcDegrees);
		OutPosts.Add(InSettings.ViewerPosition + FVector(
			FMath::Cos(AngleRad) * InSettings.CrescentRadiusCm,
			FMath::Sin(AngleRad) * InSettings.CrescentRadiusCm,
			InSettings.RopeHeightAtPostsCm));
	}
}

void FMemoryRoomClotheslineLayout::Rebuild(const TArray<float>& PhotoWidthsCm)
{
	TArray<FVector2D> Sizes;
	Sizes.Reserve(PhotoWidthsCm.Num());
	for (const float Width : PhotoWidthsCm)
	{
		const float SafeWidth = FMath::Max(Width, 1.0f);
		Sizes.Add(FVector2D(SafeWidth, SafeWidth * Settings.HeightFromWidthRatio));
	}
	RebuildFromSizes(Sizes);
}

void FMemoryRoomClotheslineLayout::RebuildFromSizes(const TArray<FVector2D>& CardSizesCm)
{
	const int32 Count = CardSizesCm.Num();
	SpanCount = FMath::Max(Posts.Num() - 1, 0);
	PageCount = 0;
	Prints.Reset();
	Prints.SetNum(Count);
	SlotPrintCounts.Reset();
	PageFirstPhoto.Reset();
	PageLastPhoto.Reset();
	if (Count == 0 || SpanCount == 0)
	{
		for (int32 Index = 0; Index < Count; ++Index)
		{
			Prints[Index].WidthCm = FMath::Max(static_cast<float>(CardSizesCm[Index].X), 1.0f);
			Prints[Index].HeightCm = FMath::Max(static_cast<float>(CardSizesCm[Index].Y), 1.0f);
		}
		return;
	}

	const float Gap = FMath::Max(Settings.PrintGapCm, 0.0f);
	const int32 PerPage = FMath::Max(Settings.PrintsPerPage, 1);

	// Pass 1: hand each photo, in order, a page and a span.
	int32 Page = 0;
	int32 Span = 0;
	int32 CountOnPage = 0;
	float UsedOnSpan = 0.0f;
	int32 CountOnSpan = 0;
	SlotPrintCounts.AddZeroed(SpanCount);
	PageFirstPhoto.Add(0);
	PageLastPhoto.Add(-1);
	PageCount = 1;

	for (int32 Index = 0; Index < Count; ++Index)
	{
		FMemoryRoomClotheslinePrint& Print = Prints[Index];
		Print.WidthCm = FMath::Max(static_cast<float>(CardSizesCm[Index].X), 1.0f);
		Print.HeightCm = FMath::Max(static_cast<float>(CardSizesCm[Index].Y), 1.0f);

		const float Usable = FMath::Max(GetSpanLengthCm(Span) - 2.0f * Settings.EndMarginCm, 0.0f);
		const bool bPageFull = CountOnPage >= PerPage;
		const bool bFits = CountOnSpan == 0 || UsedOnSpan + Gap + Print.WidthCm <= Usable;
		if (bPageFull || !bFits)
		{
			++Span;
			if (bPageFull || Span >= SpanCount)
			{
				++Page;
				Span = 0;
				CountOnPage = 0;
				SlotPrintCounts.AddZeroed(SpanCount);
				PageFirstPhoto.Add(Index);
				PageLastPhoto.Add(-1);
				PageCount = Page + 1;
			}
			UsedOnSpan = 0.0f;
			CountOnSpan = 0;
		}

		Print.Page = Page;
		Print.Span = Span;
		UsedOnSpan += (CountOnSpan > 0 ? Gap : 0.0f) + Print.WidthCm;
		++CountOnSpan;
		++CountOnPage;
		++SlotPrintCounts[SlotIndex(Page, Span)];
		PageLastPhoto[Page] = Index;
	}

	// Pass 2: centre each span's run of prints between its posts, then hang every print from the
	// rope point above its centre. The rope's sag is known now that every span's count is.
	TArray<float> Cursor;
	Cursor.SetNumZeroed(SlotPrintCounts.Num());
	TArray<float> RunWidth;
	RunWidth.SetNumZeroed(SlotPrintCounts.Num());
	for (int32 Index = 0; Index < Count; ++Index)
	{
		const FMemoryRoomClotheslinePrint& Print = Prints[Index];
		const int32 Slot = SlotIndex(Print.Page, Print.Span);
		RunWidth[Slot] += (RunWidth[Slot] > 0.0f ? Gap : 0.0f) + Print.WidthCm;
	}
	for (int32 Slot = 0; Slot < Cursor.Num(); ++Slot)
	{
		Cursor[Slot] = (GetSpanLengthCm(Slot % SpanCount) - RunWidth[Slot]) * 0.5f;
	}

	const float SlopeMaxRad = FMath::DegreesToRadians(Settings.SlopeMaxDegrees);
	for (int32 Index = 0; Index < Count; ++Index)
	{
		FMemoryRoomClotheslinePrint& Print = Prints[Index];
		const int32 Slot = SlotIndex(Print.Page, Print.Span);
		Print.AlongCm = Cursor[Slot] + Print.WidthCm * 0.5f;
		Cursor[Slot] += Print.WidthCm + Gap;

		const float Length = FMath::Max(GetSpanLengthCm(Print.Span), UE_KINDA_SMALL_NUMBER);
		const float U = Print.AlongCm / Length;
		Print.PegPoint = EvaluateRopePoint(Print.Page, Print.Span, U);

		// Yaw only toward the viewer, plus a small per-print variation.
		const FVector ToViewer = Settings.ViewerPosition - Print.PegPoint;
		const float YawDeg = FMath::RadiansToDegrees(FMath::Atan2(ToViewer.Y, ToViewer.X));
		const float Variation = Settings.HangVariationDegrees;
		const uint32 Seed = static_cast<uint32>(Index) * 4u;
		const float JitterYaw = MRCline_Hash(Seed + 1u) * Variation;
		const float JitterPitch = MRCline_Hash(Seed + 2u) * Variation * 0.5f;
		const float JitterRoll = MRCline_Hash(Seed + 3u) * Variation * 0.5f;

		// Follow a little of the rope's slope: raise the print's right edge when the rope rises
		// toward it.
		const FQuat YawQuat(FVector::UpVector, FMath::DegreesToRadians(YawDeg + JitterYaw));
		const FVector Right = YawQuat.RotateVector(FVector::RightVector);
		const FVector Tangent = EvaluateRopeTangent(Print.Page, Print.Span, U).GetSafeNormal();
		const float AlongRight = Tangent.X * Right.X + Tangent.Y * Right.Y;
		float SlopeRoll = 0.0f;
		if (FMath::Abs(AlongRight) > 0.2f)
		{
			SlopeRoll = FMath::Clamp(FMath::Atan(Tangent.Z / AlongRight) * Settings.SlopeFollow, -SlopeMaxRad, SlopeMaxRad);
		}

		const FQuat Rotation = YawQuat
			* FQuat(FVector::ForwardVector, SlopeRoll + FMath::DegreesToRadians(JitterRoll))
			* FQuat(FVector::RightVector, FMath::DegreesToRadians(JitterPitch));
		Print.Rotation = Rotation.Rotator();

		// The print turns about its top edge, so the top edge's middle stays on the rope.
		const FVector TopEdge = Print.PegPoint - FVector(0.0f, 0.0f, Settings.HangDropBelowRopeCm);
		Print.Location = TopEdge - Rotation.RotateVector(FVector(0.0f, 0.0f, Print.HeightCm * 0.5f));
	}
}

bool FMemoryRoomClotheslineLayout::EvaluateSlot(int32 PhotoIndex, float Scroll, FMemoryRoomLayoutSlot& OutSlot) const
{
	OutSlot = FMemoryRoomLayoutSlot();
	if (!Prints.IsValidIndex(PhotoIndex) || Prints[PhotoIndex].Page == INDEX_NONE)
	{
		return false;
	}
	const FMemoryRoomClotheslinePrint& Print = Prints[PhotoIndex];
	OutSlot.Location = Print.Location;
	OutSlot.Rotation = Print.Rotation;
	OutSlot.ScaleMultiplier = 1.0f;

	const float Distance = FMath::Abs(Scroll - static_cast<float>(Print.Page));
	OutSlot.Opacity = FMath::Clamp(1.0f - Distance, 0.0f, 1.0f);
	OutSlot.bVisible = OutSlot.Opacity > 0.0f;
	OutSlot.bInteractive = OutSlot.bVisible && Distance <= 0.02f;
	return OutSlot.bVisible;
}

void FMemoryRoomClotheslineLayout::GetVisibleRange(float Scroll, int32& OutFirst, int32& OutLast) const
{
	OutFirst = 0;
	OutLast = -1;
	if (PageCount == 0)
	{
		return;
	}
	const int32 FirstPage = FMath::Clamp(FMath::FloorToInt(Scroll), 0, PageCount - 1);
	const int32 LastPage = FMath::Clamp(FMath::CeilToInt(Scroll), 0, PageCount - 1);
	// Pages beyond either end of the pages are not visible at all.
	if (Scroll <= -1.0f || Scroll >= static_cast<float>(PageCount))
	{
		return;
	}
	OutFirst = PageFirstPhoto[FirstPage];
	OutLast = PageLastPhoto[LastPage];
}

void FMemoryRoomClotheslineLayout::GetScrollLimits(float& OutMin, float& OutMax) const
{
	OutMin = -0.25f;
	OutMax = static_cast<float>(FMath::Max(PageCount - 1, 0)) + 0.25f;
}

const FMemoryRoomClotheslinePrint& FMemoryRoomClotheslineLayout::GetPrint(int32 PhotoIndex) const
{
	return Prints.IsValidIndex(PhotoIndex) ? Prints[PhotoIndex] : MRCline_EmptyPrint;
}

int32 FMemoryRoomClotheslineLayout::GetPageOfPhoto(int32 PhotoIndex) const
{
	return GetPrint(PhotoIndex).Page;
}

int32 FMemoryRoomClotheslineLayout::GetSpanOfPhoto(int32 PhotoIndex) const
{
	return GetPrint(PhotoIndex).Span;
}

void FMemoryRoomClotheslineLayout::GetPhotoRangeOfPage(int32 Page, int32& OutFirst, int32& OutLast) const
{
	if (PageFirstPhoto.IsValidIndex(Page))
	{
		OutFirst = PageFirstPhoto[Page];
		OutLast = PageLastPhoto[Page];
	}
	else
	{
		OutFirst = 0;
		OutLast = -1;
	}
}

int32 FMemoryRoomClotheslineLayout::GetNearestPage(float Scroll) const
{
	return FMath::Clamp(FMath::RoundToInt(Scroll), 0, FMath::Max(PageCount - 1, 0));
}

int32 FMemoryRoomClotheslineLayout::GetPrintCountOnSpan(int32 Page, int32 Span) const
{
	if (Page < 0 || Page >= PageCount || Span < 0 || Span >= SpanCount)
	{
		return 0;
	}
	return SlotPrintCounts[SlotIndex(Page, Span)];
}

FTransform FMemoryRoomClotheslineLayout::GetHomeTransform(int32 PhotoIndex) const
{
	const FMemoryRoomClotheslinePrint& Print = GetPrint(PhotoIndex);
	return FTransform(Print.Rotation, Print.Location);
}

FVector FMemoryRoomClotheslineLayout::GetPegPoint(int32 PhotoIndex) const
{
	return GetPrint(PhotoIndex).PegPoint;
}

FVector FMemoryRoomClotheslineLayout::GetPegPointAtFraction(int32 PhotoIndex, float Fraction) const
{
	const FMemoryRoomClotheslinePrint& Print = GetPrint(PhotoIndex);
	if (Print.Page == INDEX_NONE)
	{
		return Print.PegPoint;
	}
	FVector Start;
	FVector End;
	GetSpanEndpoints(Print.Span, Start, End);
	const FVector Chord = (End - Start).GetSafeNormal();
	// Which way along the rope is the print's local +Y (its right edge)?
	const FVector Right = Print.Rotation.RotateVector(FVector::RightVector);
	const float Direction = (Chord.X * Right.X + Chord.Y * Right.Y) >= 0.0f ? 1.0f : -1.0f;
	const float Length = FMath::Max(GetSpanLengthCm(Print.Span), UE_KINDA_SMALL_NUMBER);
	const float Along = Print.AlongCm + Direction * (Fraction - 0.5f) * Print.WidthCm;
	return EvaluateRopePoint(Print.Page, Print.Span, Along / Length);
}

bool FMemoryRoomClotheslineLayout::GetSpanEndpoints(int32 Span, FVector& OutStart, FVector& OutEnd) const
{
	if (Span < 0 || Span >= SpanCount || !Posts.IsValidIndex(Span + 1))
	{
		OutStart = FVector::ZeroVector;
		OutEnd = FVector::ZeroVector;
		return false;
	}
	OutStart = Posts[Span];
	OutEnd = Posts[Span + 1];
	return true;
}

float FMemoryRoomClotheslineLayout::GetSpanLengthCm(int32 Span) const
{
	FVector Start;
	FVector End;
	return GetSpanEndpoints(Span, Start, End) ? FVector::Dist(Start, End) : 0.0f;
}

float FMemoryRoomClotheslineLayout::GetSpanSagCm(int32 Page, int32 Span) const
{
	const float Loaded = Settings.SagUnloadedCm + Settings.SagPerPrintCm * static_cast<float>(GetPrintCountOnSpan(Page, Span));
	return FMath::Min(Loaded, Settings.SagMaxCm);
}

FVector FMemoryRoomClotheslineLayout::EvaluateRopePoint(int32 Page, int32 Span, float U) const
{
	FVector Start;
	FVector End;
	if (!GetSpanEndpoints(Span, Start, End))
	{
		return FVector::ZeroVector;
	}
	// Parabola hung below the chord: zero at both posts, the full sag at mid-span.
	const float Sag = GetSpanSagCm(Page, Span);
	return FMath::Lerp(Start, End, U) - FVector(0.0f, 0.0f, 4.0f * Sag * U * (1.0f - U));
}

FVector FMemoryRoomClotheslineLayout::EvaluateRopeTangent(int32 Page, int32 Span, float U) const
{
	FVector Start;
	FVector End;
	if (!GetSpanEndpoints(Span, Start, End))
	{
		return FVector::ForwardVector;
	}
	const float Sag = GetSpanSagCm(Page, Span);
	return (End - Start) - FVector(0.0f, 0.0f, 4.0f * Sag * (1.0f - 2.0f * U));
}

void FMemoryRoomClotheslineLayout::GetRopeSamples(int32 Page, int32 Span, int32 SegmentCount, TArray<FVector>& Out) const
{
	Out.Reset();
	const int32 Segments = FMath::Max(SegmentCount, 1);
	for (int32 Index = 0; Index <= Segments; ++Index)
	{
		Out.Add(EvaluateRopePoint(Page, Span, static_cast<float>(Index) / static_cast<float>(Segments)));
	}
}
