// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "Layout/MemoryRoomLayout.h"

// The Meadow clothesline's numbers (artist.md, "TONIGHT: clothesline, geometry spec"). Centimetres
// unless named otherwise. The layout's local space is the same as the manager's layout space:
// X forward, Y right, Z up, the viewer's spawn point at ViewerPosition.
struct FMemoryRoomClotheslineSettings
{
	// Rope sag at mid-span with nothing hanging on it, then 2 cm more for every print on the span,
	// never more than SagMaxCm.
	float SagUnloadedCm = 18.0f;
	float SagPerPrintCm = 2.0f;
	float SagMaxCm = 28.0f;

	// Gap between neighbouring prints on one span, measured card edge to card edge.
	float PrintGapCm = 10.0f;
	// Keep prints this far from each post along the rope.
	float EndMarginCm = 12.0f;
	// A page is at most this many prints; the rest go to the next page.
	int32 PrintsPerPage = 15;

	// How far the print's top edge hangs below the rope's peg contact point. 0 = the top edge sits
	// on the contact point.
	float HangDropBelowRopeCm = 0.0f;

	// When the caller gives widths only, the card height is Width * this.
	float HeightFromWidthRatio = 0.75f;

	// How much of the rope's local slope a print follows (0 = hangs plumb), and the cap in degrees.
	float SlopeFollow = 0.1f;
	float SlopeMaxDegrees = 3.0f;

	// Deterministic per-print hang variation: yaw is within this many degrees, pitch and roll
	// within half of it, so the line does not look ruled.
	float HangVariationDegrees = 1.5f;

	// Where the prints face (yaw only). The player's spawn point.
	FVector ViewerPosition = FVector::ZeroVector;

	// Default posts (BuildCrescentPosts): an open crescent around the viewer.
	int32 PostCount = 4;
	float CrescentRadiusCm = 300.0f;
	float CrescentArcDegrees = 150.0f;
	float RopeHeightAtPostsCm = 178.0f;
};

// One print's resting place on the line.
struct FMemoryRoomClotheslinePrint
{
	// INDEX_NONE for a print no span could take (there are no spans).
	int32 Page = INDEX_NONE;
	int32 Span = INDEX_NONE;
	// Card size (border included) in centimetres.
	float WidthCm = 0.0f;
	float HeightCm = 0.0f;
	// Distance of the card's centre from the span's start post, along the post-to-post chord.
	float AlongCm = 0.0f;
	// Where the rope meets the print: the middle of its top edge.
	FVector PegPoint = FVector::ZeroVector;
	// The print actor's centre, and its facing (front is local +X, width local Y, height local Z).
	FVector Location = FVector::ZeroVector;
	FRotator Rotation = FRotator::ZeroRotator;
};

/**
 * The Meadow clothesline: prints hang by their top edge from wooden pegs on sagging ropes
 * strung between posts. Pure maths: no actors, no world. A later actor draws the ropes and
 * pegs from the same functions the prints are placed with, so they cannot disagree.
 *
 * N posts make N-1 spans. Photos fill span 0 of page 0 first, then span 1, and so on; when a
 * span is full (by width) or a page has PrintsPerPage prints, the next photo starts the next
 * span, then the next page. Scroll is in pages: 0 shows page 0, 1 shows page 1; between two
 * whole numbers the two pages cross-fade.
 *
 * Rope shape: a parabola from post to post whose mid-span sag grows with the number of prints
 * on that span of that page. Prints hang from the point of the rope above their centre. A peg
 * stays on the rope when its print is taken, so the sag depends on the assigned prints, not on
 * which are currently on the line.
 */
class MEMORYROOM_API FMemoryRoomClotheslineLayout : public IMemoryRoomLayout
{
public:
	FMemoryRoomClotheslineLayout();

	FMemoryRoomClotheslineSettings Settings;

	// --- Posts ---
	// Rope attachment points in order along the line (at least 2 for any span). Call Rebuild after.
	void SetPosts(const TArray<FVector>& InPosts);
	const TArray<FVector>& GetPosts() const { return Posts; }
	// Settings.PostCount points on an arc of Settings.CrescentArcDegrees at Settings.CrescentRadiusCm
	// around ViewerPosition, centred on +X, at rope height. The default posts.
	static void BuildCrescentPosts(const FMemoryRoomClotheslineSettings& InSettings, TArray<FVector>& OutPosts);

	// --- IMemoryRoomLayout ---
	virtual const TCHAR* GetLayoutName() const override { return TEXT("Clothesline"); }
	// Card widths only: heights come from Settings.HeightFromWidthRatio.
	virtual void Rebuild(const TArray<float>& PhotoWidthsCm) override;
	virtual int32 Num() const override { return Prints.Num(); }
	virtual bool EvaluateSlot(int32 PhotoIndex, float Scroll, FMemoryRoomLayoutSlot& OutSlot) const override;
	virtual void GetVisibleRange(float Scroll, int32& OutFirst, int32& OutLast) const override;
	virtual void GetScrollLimits(float& OutMin, float& OutMax) const override;

	// Same, with real card sizes (X = width, Y = height, centimetres, border included).
	void RebuildFromSizes(const TArray<FVector2D>& CardSizesCm);

	// --- Queries ---
	int32 GetPageCount() const { return PageCount; }
	int32 GetSpanCount() const { return SpanCount; }
	// The print's page, span and placement. Invalid index returns a default (Page INDEX_NONE).
	const FMemoryRoomClotheslinePrint& GetPrint(int32 PhotoIndex) const;
	int32 GetPageOfPhoto(int32 PhotoIndex) const;
	int32 GetSpanOfPhoto(int32 PhotoIndex) const;
	// The photos on a page are PageFirst..PageLast inclusive (Last < First = empty page).
	void GetPhotoRangeOfPage(int32 Page, int32& OutFirst, int32& OutLast) const;
	// The page the scroll value shows most (rounded and clamped).
	int32 GetNearestPage(float Scroll) const;
	// The scroll value that shows a page alone.
	static float GetScrollForPage(int32 Page) { return static_cast<float>(Page); }
	int32 GetPrintCountOnSpan(int32 Page, int32 Span) const;

	// The transform a print returns to (centre and facing), and the rope point it hangs from.
	FTransform GetHomeTransform(int32 PhotoIndex) const;
	FVector GetPegPoint(int32 PhotoIndex) const;
	// A point on the rope along the print's top edge: Fraction 0 = left edge, 1 = right edge
	// (0.18 and 0.82 for the two pegs). Seen from the viewer, the left edge is at the print's
	// local -Y. Returns the rope point when the index is invalid.
	FVector GetPegPointAtFraction(int32 PhotoIndex, float Fraction) const;

	// --- Rope, for the actor that draws it ---
	// Post-to-post chord of a span. False when the span does not exist.
	bool GetSpanEndpoints(int32 Span, FVector& OutStart, FVector& OutEnd) const;
	// Mid-span sag of this span on this page: SagUnloaded + 2 per print, capped. A page or span
	// without prints gets the unloaded sag.
	float GetSpanSagCm(int32 Page, int32 Span) const;
	// The rope at U in 0..1 from the start post to the end post, and its direction there.
	FVector EvaluateRopePoint(int32 Page, int32 Span, float U) const;
	FVector EvaluateRopeTangent(int32 Page, int32 Span, float U) const;
	// SegmentCount + 1 points from post to post, appended after Out.Reset(). Reserve Out once at
	// setup and this never allocates.
	void GetRopeSamples(int32 Page, int32 Span, int32 SegmentCount, TArray<FVector>& Out) const;

private:
	int32 SlotIndex(int32 Page, int32 Span) const { return Page * SpanCount + Span; }
	float GetSpanLengthCm(int32 Span) const;

	TArray<FVector> Posts;
	TArray<FMemoryRoomClotheslinePrint> Prints;
	// Per (page, span): print count. Index = Page * SpanCount + Span.
	TArray<int32> SlotPrintCounts;
	// Per page: first and last photo index.
	TArray<int32> PageFirstPhoto;
	TArray<int32> PageLastPhoto;
	int32 PageCount = 0;
	int32 SpanCount = 0;
};
