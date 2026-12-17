// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "Layout/MemoryRoomLayout.h"

// How big a template slot wants its photo, as a share of one page's area (artist.md: the hero
// takes 40-55% of a page, the others 12-25%). A slot may give less when the photo's shape does
// not suit its box.
enum class EMemoryRoomAlbumSlotSize : uint8
{
	Hero,
	Medium,
	Small
};

// One photo position in a hand-made collage template. Authored in spread centimetres on the
// reference page (32 x 28 cm): U runs across the open spread from the spine (negative = left
// page, positive = right page), V runs up the page from its middle. The photo, after its roll,
// must fit inside the box centred on the slot.
struct FMemoryRoomAlbumTemplateSlot
{
	float CentreU = 0.0f;
	float CentreV = 0.0f;
	float BoxWidth = 10.0f;
	float BoxHeight = 10.0f;
	EMemoryRoomAlbumSlotSize Size = EMemoryRoomAlbumSlotSize::Small;
	// In-plane tilt. Hero 0 to +-2 degrees, others +-3 to +-7, neighbours turning opposite ways.
	float RollDegrees = 0.0f;
	// Higher sits on top where two prints overlap a little.
	int32 ZOrder = 0;
};

struct FMemoryRoomAlbumTemplate
{
	const TCHAR* Name = TEXT("");
	// Slots in reading order (left page first, top to bottom); photos fill them in this order.
	const FMemoryRoomAlbumTemplateSlot* Slots = nullptr;
	int32 NumSlots = 0;
};

// The album's numbers. Centimetres unless named otherwise.
struct FMemoryRoomAlbumSettings
{
	// One page of the black album card. The templates are authored on a 32 x 28 page and
	// stretch with these.
	float PageWidthCm = 32.0f;
	float PageHeightCm = 28.0f;

	// Clear card around the photos: to the outer edges, and to the spine.
	float OuterMarginCm = 2.5f;
	float GutterMarginCm = 2.0f;

	// Target photo area per size class, as a share of one page's area.
	float HeroAreaFraction = 0.50f;
	float MediumAreaFraction = 0.22f;
	float SmallAreaFraction = 0.156f;

	// Photos narrower or wider than this are treated as this (height / width 2:1 to 1:2).
	float MinAspect = 0.5f;
	float MaxAspect = 2.0f;
	// Aspect (width / height) used when none was given for a photo.
	float DefaultAspect = 1.5f;

	// Hand-made feel: each photo's centre moves up to this far from its template spot (never
	// more than 1 cm), and its roll moves up to RollJitterDegrees inside its class's band.
	float MaxJitterCm = 1.0f;
	float RollJitterDegrees = 0.6f;
	// Changes every spread's template and every jitter, for a different but stable album.
	int32 Seed = 0;

	// Height of a print's centre above the page, and the extra lift per z-order step so
	// overlapping prints never fight.
	float PageLiftCm = 0.1f;
	float ZStepCm = 0.15f;

	// Where the book rests for a seated player (overnight-spatial contract): the spread centre
	// 50 cm ahead and 35 cm below the eyes, the page plane tilted 20 degrees toward the player.
	float BookForwardCm = 50.0f;
	float BookBelowEyeCm = 35.0f;
	float BookTiltDegrees = 20.0f;
};

// Where one photo sits on its spread. Spread centimetres (see FMemoryRoomAlbumTemplateSlot).
struct FMemoryRoomAlbumPlacement
{
	int32 Spread = INDEX_NONE;
	int32 Template = INDEX_NONE;
	int32 Slot = INDEX_NONE;
	int32 ZOrder = 0;
	// The template's spot for this slot, scaled to the page size, before jitter.
	FVector2D NominalCentre = FVector2D::ZeroVector;
	// The spot after jitter: where the print's centre rests.
	FVector2D Centre = FVector2D::ZeroVector;
	// The whole print (border included): X across the page, Y up the page, before roll.
	FVector2D Size = FVector2D::ZeroVector;
	float RollDegrees = 0.0f;
	// The resting transform in book space with the spread open.
	FVector LocalLocation = FVector::ZeroVector;
	FQuat LocalRotation = FQuat::Identity;
};

/**
 * The photo album: photos packed in order into book spreads, each spread arranged by one of
 * eight hand-made collage templates.
 *
 * Local space is the open book: origin on the page surface at the spine, halfway up the page;
 * X runs up the page (away from the reader), Y to the right across the spread, Z out of the
 * page. A print resting on a page faces +Z. The manager places this space at the book's world
 * transform (MakeBookTransform gives the stand's pose from the eye).
 *
 * Scroll is the spread position: spread k is open at Scroll k. Between k and k+1 the leaf is
 * turning: spread k's right-page prints ride the leaf up over the spine, spread k+1's left-page
 * prints ride its back down, and only spreads k and k+1 are laid out. Templates are chosen per
 * spread by a hash of the spread index (and Seed), so the same album always looks the same.
 *
 * Call SetPhotoAspects before Rebuild so each slot can suit its photo's shape; Rebuild's widths
 * only set the scale multiplier that turns a photo's own width into its slot width.
 */
class MEMORYROOM_API FMemoryRoomAlbumLayout : public IMemoryRoomLayout
{
public:
	FMemoryRoomAlbumSettings Settings;

	// --- IMemoryRoomLayout ---
	virtual const TCHAR* GetLayoutName() const override { return TEXT("Album"); }
	virtual void Rebuild(const TArray<float>& PhotoWidthsCm) override;
	virtual int32 Num() const override { return Placements.Num(); }
	virtual bool EvaluateSlot(int32 PhotoIndex, float Scroll, FMemoryRoomLayoutSlot& OutSlot) const override;
	virtual void GetVisibleRange(float Scroll, int32& OutFirst, int32& OutLast) const override;
	virtual void GetScrollLimits(float& OutMin, float& OutMax) const override;

	// --- Album ---
	// Each photo's width / height. Kept until the next call; photos past its end use
	// Settings.DefaultAspect.
	void SetPhotoAspects(const TArray<float>& AspectRatios);

	int32 GetSpreadCount() const { return SpreadFirstPhoto.Num() > 0 ? SpreadFirstPhoto.Num() - 1 : 0; }
	// The spread holding photo i (FMemoryRoomPhotoHome::AlbumSpread), or INDEX_NONE.
	int32 GetSpreadForPhoto(int32 PhotoIndex) const;
	// The photos on one spread. OutLast < OutFirst when the spread does not exist.
	void GetSpreadPhotoRange(int32 Spread, int32& OutFirst, int32& OutLast) const;
	// The template a spread uses, or INDEX_NONE.
	int32 GetTemplateForSpread(int32 Spread) const;
	const FMemoryRoomAlbumPlacement* GetPlacement(int32 PhotoIndex) const;

	// Photo i resting on its page with its spread open, in book space. This is the print's home
	// for let-go and pull-back. False for an unknown photo.
	bool GetHomeLocal(int32 PhotoIndex, FTransform& OutLocal) const;
	// The same, in the world, given the book's world transform.
	bool GetHomeWorld(int32 PhotoIndex, const FTransform& BookWorld, FTransform& OutWorld) const;

	// How far the turning leaf has risen from the right page, 0 to 180 degrees about the spine
	// (book +X). 0 when a spread lies open. The book actor turns its page mesh by the same angle.
	static float GetLeafAngleDegrees(float Scroll);
	// Photos whose textures should be resident: the open spread(s) plus one either side.
	void GetPrefetchRange(float Scroll, int32& OutFirst, int32& OutLast) const;

	// The book's world transform for a seated player whose eyes are at EyeWorld: ahead along the
	// eye's yaw, below the eye, page plane tilted toward the player.
	static FTransform MakeBookTransform(const FTransform& EyeWorld, const FMemoryRoomAlbumSettings& InSettings);

	// --- Templates (static data, shared by every album) ---
	static int32 GetTemplateCount();
	static const FMemoryRoomAlbumTemplate& GetTemplate(int32 TemplateIndex);

	// Places one photo of the given aspect in one template slot, with the jitter photo
	// PhotoIndex gets: the same maths Rebuild uses. Spread is left INDEX_NONE.
	static FMemoryRoomAlbumPlacement ComputePlacement(const FMemoryRoomAlbumSettings& InSettings, int32 TemplateIndex,
		int32 SlotIndex, float Aspect, int32 PhotoIndex);

private:
	// Fewest conflicts between slot box shapes and photo shapes wins; the hash breaks ties.
	int32 ChooseTemplate(int32 Spread, int32 FirstPhoto, int32 Remaining, int32 PreviousTemplate) const;
	float GetAspect(int32 PhotoIndex) const;

	TArray<float> Aspects;
	TArray<float> InputWidths;
	TArray<FMemoryRoomAlbumPlacement> Placements;
	// First photo of each spread, plus one past the last photo at the end.
	TArray<int32> SpreadFirstPhoto;
	TArray<int32> SpreadTemplate;
};
