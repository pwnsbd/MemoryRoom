# MemoryRoom: art direction proposal (artist voice)

Written 2026-12-16, overnight. Quest 3, UE 5.9 mobile renderer, baked lighting, 72 fps.
I own taste here, but every pick below is meant to be argued with by the interaction, sound and architecture voices. Where I give a number, it is a starting point to change in the headset, not a rule.

**One idea runs through all six sections: *every photo is a physical print*.** It has paper thickness, a warm off-white border, a back side, weight, and something holding it (a peg, a corner mount, a frame). Screens are flat, glowing and weightless. Prints are none of those things. If we stay strict about this, the "screen to space" move Pawan wants happens without us explaining it.

House rules for every space:
- **Paper white is never pure white.** Border `#F3EEE4`, the back of a print `#E9E2D3`, ink `#2B2420`.
- **Photos must read true at every time of day.** The photo material is the baked lit base colour plus the photo texture in Emissive at 0.30 (0.55 at Night), so a print by the campfire is still readable and never turns into a glowing screen. NEEDS HEADSET: the emissive amount.
- **Text in the world is printed or engraved on a surface**: ink on paper tags, debossed in leather, stamped in brass. Nothing floats.
- **Legibility floor on Quest 3 (about 25 px per degree):** cap height of at least 1.1° of visual angle. That is ≥ 1.9 cm at 100 cm, ≥ 1.3 cm at 70 cm, ≥ 0.9 cm at 45 cm. Contrast ≥ 7:1. Sentence case everywhere ("Morning", not "MORNING"), because sentence case reads faster at low resolution.
- **Sizes and positions follow the floor, not the camera.** Head height varies, so assume a 165 cm standing eye and a 120 cm seated eye, and NEEDS HEADSET for both.

---

## 1. Meadow: photos that belong

Ranked:

1. **Clothesline with wooden pegs (TONIGHT).** Everyone knows it: drying prints in a darkroom, laundry in a garden. A rope sags under weight, prints hang from their top edge, and wind moves them in sequence. That single detail sells weight better than anything else.
2. **Prints tucked into the existing vine with leaf clips.** Keeps the helix that already works. Each print is tilted 3–8° into the vine, with one or two ivy leaves overlapping its corner in front of the photo. Cheaper, but the vine still floats in the air, so the "floating" complaint only partly goes away.
3. **Lantern frames on shepherd's hooks pushed into the grass.** An iron hook 160 cm tall with a small glass-fronted frame hanging from it. Beautiful at Night (the lantern glows). It costs more because each hook is a placed prop, and it holds fewer photos.
4. **Prints leaning on things:** against rocks, against tree trunks, on a small easel. The most natural look, but placement depends on the terrain, so it is hard to fill with any number of photos.

### TONIGHT: clothesline, geometry spec

Layout (top view, player spawn at the origin facing +X):
- **3 spans** form an open crescent around the player at a **radius of 300 cm**, covering **150°** (from -75° to +75° of forward). Each span is a straight line between two posts, about 260 cm per post-to-post segment. That means **4 posts** making 3 spans. (If the architect wants more photos: a second, lower rope on the same posts at 105 cm doubles the capacity.)
- **Posts:** weathered timber, 8 × 8 cm square, **190 cm** above ground, tops chamfered 1 cm. Colour `#7A6A55`, roughness 0.85. A Megascans wooden post or fence post is fine. Where a real tree sits within 60 cm of a post position, tie the rope to the tree instead and drop that post.
- **Rope:** jute, diameter **0.8 cm**, colour `#B9A27C`, roughness 0.9. Shape: a catenary (or parabola) with **sag 18 cm** at mid-span when empty. The rope height at the posts is 178 cm.
- **Prints:** the long edge of the photo area is **36 cm**, and the short edge follows the photo's aspect ratio. The border is **2.0 cm** on the top and sides and **6.0 cm** at the bottom (a Polaroid proportion, and the bottom strip is where a date can be written later). Thickness **0.35 cm**: real paper would vanish at this resolution, so this reads as a mounted card. Border colour `#F3EEE4`, back colour `#E9E2D3`, roughness 0.75, the edges a slightly darker `#D8CFBE`.
- **Pegs:** 2 per print, each **7.2 × 1.0 × 1.4 cm**, made of two wooden halves (`#C9A878`) with a 0.2 cm steel spring (`#8C8C88`). Placed **at 18% and 82%** of the print width, clamping 2.5 cm of the top border.
- **Spacing:** a **10 cm** gap between prints. With mixed aspect ratios that gives about 5 prints per span, so 15 photos in view. Anything beyond that is paginated (see section 6, the arrival of a new bundle), never crammed.
- **Hang height:** the print's top edge sits on the rope, so for a landscape print the centre is about 150 cm (that is eye level minus 15 cm, which gives a comfortable 8–10° downward look at 300 cm).
- **Facing:** each print turns to face the player's spawn, yaw only. No pitch toward the head: real hanging paper hangs vertically.
- **Sag under load:** add 2 cm of extra sag per print on the span, up to 28 cm. The rope deforms to the peg points (simplest: a spline through the peg positions).

How the sway should read (weight, not jelly):
- Each print pivots around its **top edge** (the peg line), with no translation.
- Pitch swing amplitude **2–4°**, yaw twist **1–2°**, period **2.6–3.4 s** randomised per print.
- **Wind travels along the line:** a gust is a phase offset moving at **1.5 m/s** along each span, so prints move one after another, never all in unison. Every 8–14 s a gust doubles the amplitude for about 1.5 s.
- Damping: after a gust the motion settles over 2 full periods. No print should ever spin, flip, or swing above 8°.
- When a print is grabbed and returned, it lands with a 6° swing that settles over about 2 s, with the pegs snapping closed (sound designer: a small wooden click).
- Implementation hint for the architect: a vertex-shader sway or a component rotation driven by a sine function is enough. No physics needed.

How to judge it in a render:
- [ ] From spawn at eye height (165 cm), all three spans are visible in a 100° horizontal FOV, and no print is cut by a post.
- [ ] The rope visibly sags (it is not a straight line) and dips more where prints hang.
- [ ] Every print shows a thick border, and the bottom strip is visibly deeper than the top.
- [ ] Zoom on a peg: two halves and a spring are distinguishable at 100 cm.
- [ ] No print hovers: there is a visible contact between peg, print and rope (the gap is under 0.5 cm).
- [ ] Prints are upright (tilt from vertical under 1° at rest). Check that rotators were built with keywords (see the agent notes).
- [ ] At Night, prints stay readable and do not glow like screens: the border is darker than the photo's brightest white.
- [ ] Sequence: 2-second clip or 4 frames 0.4 s apart, where the wind visibly travels left to right.
- NEEDS HEADSET: radius 300 cm versus 250 cm, the sway amplitude (calm versus seasick), the emissive amount at Night.

---

## 2. The scene as the menu (no floating box)

Principle: **every menu row becomes one object you could find in a real meadow.** All of them sit together on one surface, so the "menu" is a place you turn toward, not a window that opens. The controller menu button stops opening a panel. Instead it **turns attention** to that place: the table's lantern brightens, a faint warm light pool grows under it, and (if the player has walked more than 4 m away) the table glides through the grass to 120 cm in front of them over 0.8 s. That gives us a middle ground with the interaction voice: the button still works, but what it reveals is the world.

### Object for each row (ranked option first)

| Menu row | TONIGHT object | Alternatives (ranked) |
|---|---|---|
| Choose folder | **Bundles of prints tied with twine, with a paper tag** (folder name in ink), lying in an open wooden crate | Photo boxes with handwritten lids; album spines on a small shelf (the Album Room uses the spines) |
| Time of day | **Four flat river stones** with engraved glyphs: rising sun, sun, setting sun, crescent moon | 1) grab the sun or moon in the sky and drag it along its arc, snapping to the 4 baked views (the biggest wow, for later); 2) a brass lantern you lift and lower |
| Particles (fireflies / pollen) | **Glass jar with a cork.** Cork on means particles off; pull the cork and the fireflies drift out | A dandelion clock you blow on (the sound voice will love it); a jar per particle type |
| Music volume | **Small wooden table radio** with one large brass knob (0–270° turn equals 0–100%) and a cloth speaker grille | A music box with a crank; a gramophone horn you turn toward or away from you |
| Switch space | **Postcards pinned upright** in a slot on the table, one per space (an Album Room picture, a hallway picture). Lift one and hold it to your face: the card fills your view and you step through it | A freestanding door frame in the grass; a window frame showing the other space |

### TONIGHT: keeper's table, geometry spec

- **Table:** weathered rustic side table, top **90 × 55 cm**, height **82 cm**, 4 cm-thick top, wood `#6E5A44`, roughness 0.8. Placed at **35° to the left of forward, 120 cm from spawn**, its long edge facing the player. (Left side, so that a right-handed grab doesn't sweep across the photos. The interaction voice decides whether it mirrors for left-handed users.)
- **Light:** a small hurricane lantern at the back left corner (base 12 cm, height 26 cm). Its glow is emissive `#FFB46B`, baked into a 60 cm warm pool on the table top. This is the "menu is here" signal.
- **Layout on the table top**, from left to right (player's view):
  1. **Crate** 40 × 28 × 14 cm, open, wood `#8B7356`. Holds up to 6 bundles of 4 × 6 cm prints, each 2.5 cm thick, tied with twine `#B9A27C`. Each bundle has a **tag 7 × 3.5 cm** in `#F3EEE4` with ink `#2B2420` text, **cap height 1.4 cm** (the tag tilts 25° toward the player so it reads at 120 cm with lean-in), sentence case, a humanist serif or rounded sans with no thin strokes. More than 6 folders: the crate holds 6, and the 7th tag reads "More…" and swaps the bundles.
  2. **Four stones**, each about 9 × 7 × 2.5 cm, river grey `#8E8A82`, in a gentle arc in front of the crate. Glyphs engraved 4 cm tall with a light infill `#EDE6D6` (contrast about 4:1 on the stone, which is fine for icons, not text). The active stone sits raised on a moss pad `#5E7A3A`, and the others lie flat.
  3. **Jar**: 10 cm diameter, 16 cm tall, slightly green glass, cork `#B08A5E`. 5–8 tiny emissive points drift inside when off; outside when on.
  4. **Radio**: 26 × 14 × 16 cm, walnut `#5A3E2B`, cream grille `#D8CCB4`, brass knob **5 cm diameter** `#B08D57` with a clear pointer notch and 5 tick marks.
  5. **Postcard slot:** a wooden block 20 × 4 × 3 cm at the right back corner, holding 2 cards **15 × 10 cm**, standing upright, each a picture of the destination space with a handwritten caption on the white bottom strip ("Album room", "Hallway"), cap height 1.3 cm.
- **Hover feedback** (laser or hand): the object lifts 1.0 cm over 0.12 s, a warm rim light `#FFD9A8` appears at 25% strength, and its tag or label gets a second line (for example the folder's photo count, "124 photos"). Never scale an object up by more than 4%.
- **Selection feedback:** a physical answer, not a highlight. The stone rolls onto the moss pad; the cork pops out; the knob clicks between ticks; the bundle lifts up and its twine unties.

How to judge it in a render:
- [ ] From spawn, a single 100° view can see the photos and the table, and the table is clearly "something you could walk up to".
- [ ] Every tag reads at 120 cm in a 1:1 crop of a 1832-px-wide eye buffer.
- [ ] The lantern light pool is the warmest, brightest spot near the player in every time of day.
- [ ] Nothing on the table floats: each object casts a baked contact shadow.
- [ ] Night: the table can be found in under 2 seconds of looking around.
- NEEDS HEADSET: table height (82 cm standing; for seated play the same table at 62 cm), whether 120 cm feels like "mine" or "someone else's".

### Fallback: if a panel has to stay tonight

The smoky glass fails because the meadow behind it has detail at every frequency. On Quest we can't afford a real scene blur, so do the opposite: **make the glass close to opaque and keep the glass look only at the edges.**
- Panel fill `#1C1F22` at **opacity 0.88** (0.92 at Morning and Day, when the background is bright).
- No scene-colour blur (too expensive on the mobile renderer). If a frosted look is wanted, use a **static, pre-blurred texture** of the current time-of-day sky at 6% strength over the fill.
- Edge: 1 px inner highlight `#FFFFFF` at 18%, 3 cm corner radius, and a soft drop-shadow quad 4 cm below and behind it at 20%.
- Text `#F5F1EA`, **semibold** (never light or thin), sentence case, cap height **≥ 1.9 cm at 100 cm**, line height 1.35, left-aligned. Secondary text `#BEB7AC` (still ≥ 7:1 on the fill).
- Distance 90–110 cm, centre 10° below eye level, tilted 10° up toward the face.
- Judge it: the 1:1 crop of the panel over the brightest part of the Day sky and over the grass must read; the contrast ratio measured on the screenshot must be ≥ 7:1.

---

## 3. Album Room

Mood in one line: **late afternoon in a mountain cabin, the fire just lit, a book on your lap.** Calm, warm, material. The window is the stage.

### Layout (top view; origin = the seated player's head, facing +X, distances in cm)

```
                      +X (forward)
        ┌──────────── window wall, 450 ahead ────────────┐
        │   glass 600 wide × 320 tall, 3 steel mullions  │
        │                                                 │
        │        [ big-picture stage: 200 wide at 350 ]  │
        │                                                 │
 shelf  │                                                 │  fireplace
 wall   │              [ reading table 55 ]               │  hearth centre
 -250 Y │        [album on cradle, 50 ahead, 62 high]     │  +220 Y (right, 90°)
 albums │                                                 │  opening 90 × 75
 = the  │      [side table +45 Y, +10 X: whiskey/milk]    │
 folder │                 (( PLAYER in armchair ))        │
 menu   │                                                 │
        └──────────── back wall, 300 behind ─────────────┘
```

- **Room:** 700 deep (from the back wall at -300 to the window at +450, adjusted) × 520 wide, ceiling **340 cm** with 3 exposed timber beams 22 × 28 cm, `#4A3A2C`.
- **Armchair:** a leather wingback, `#6B3E26`, its seat height 45 cm. The player's eye sits about 120 cm above the floor. NEEDS HEADSET: match the real chair or sofa; if the player stands, the room should still work, and only the album rises.
- **Reading table:** in front, 55 cm ahead, walnut `#5A3E2B`, top 70 × 45 cm at **62 cm high**. The album rests on a **cradle tilted 20°** toward the player, so the open spread sits about 50 cm from the eyes and 35° below eye level, where a real lap book sits.
- **Side table (right hand):** 45 cm right, 10 cm forward, top 40 cm round at 55 cm high. A heavy crystal tumbler with 2 cm of amber whiskey (`#A8641E`, translucent) and a decanter. **Kid mode:** a glass of milk (`#F4F1EA`) and two cookies on a plate. Same position, same light.
- **Fireplace (right side, 90°):** hearth centre 220 cm to the right, a fieldstone surround 180 wide × 150 tall, opening 90 × 75, a log stack beside it. Megascans stone and logs.
- **Shelf wall (left side, 90°):** 250 cm to the left, a floor-to-ceiling oak bookshelf 300 wide. **Album spines are the folder menu:** each folder is a cloth-bound album spine with its name debossed in gold foil (cap height **2.6 cm** at 250 cm, since this is read from the chair). You pick one by pointing, and it slides out and flies gently to the cradle, replacing the current album, which returns to the shelf. Real-world memory: take a book off the shelf, put it back.
- **Floor:** wide oak planks `#8A6A4A`, a wool rug 240 × 170 `#B8A58C` under the chair and table.
- **Behind the player:** a dim back wall with a door (the way to other spaces, see the postcards in section 2: in this room they sit on the mantel).

### Lighting (all baked except the fire flicker)

- **Fire:** 2000–2200 K (`#FF9A4D`), the key light on the right side of the face and album.
- **Reading lamp** (floor lamp, back left of the chair): 2900 K (`#FFC38A`), a soft pool on the album, so the album is the brightest warm surface in the room.
- **Window light:** soft daylight, 6000 K (`#DCE8F2`), with a green bounce from the view outside on the floor near the window. This warm-inside / cool-outside contrast is the whole look.
- **Fire flicker on Quest:** a single **movable point light**, radius 300 cm, no shadows, its intensity driven by noise **±12% at 0.3–3 Hz**, layered over the baked fire light. The flames themselves are an emissive flipbook card pair plus a 4-particle ember system. NEEDS HEADSET: whether ±12% is cosy or nervous.
- When a photo is thrown up to the stage: room lights dim **30% over 0.6 s** (like a cinema), except the fire.

### The view outside

- Green alpine mountains under late afternoon light: a **cylindrical backdrop card** (a large curved mesh at 15–40 km apparent scale with an unlit painted or photo texture, collision off), a middle layer of Megascans meadow and a few conifers sloping down away from the window, and a near layer (a wooden deck rail) to give depth.
- Colours: near grass `#5E7A3A`, distant mountains `#7F9A8A` turning blue-grey `#A9B8BD` with distance, sky `#CFE0EA` to `#F4EBD9` at the horizon.

### The album

- **Closed:** 38 × 32 × 4.5 cm. **Open spread:** 76 × 32 cm.
- **Cover:** forest-green cloth `#3E4A3D` with corner tips in brown leather `#5A3A26`; the title (the folder name) debossed and gold-foiled `#C8A45A`. Alternative cover for later: tan leather with stitching.
- **Pages:** **black album card `#1E1B18`** with a faint paper grain: photos look the most alive on black, and it is the classic family album. A glassine interleaf (semi-transparent, `#EDE6D6` at 35%) appears on every page turn as a nice extra, not tonight.
- **Page edge stack:** visible thickness of about 0.12 cm per leaf on the open edge, up to 2.5 cm, so the book shows how much is left.
- **Collage rules for a spread (each page is 38 × 32 cm):**
  - **4–7 photos** per spread.
  - **One hero photo** per spread taking 40–55% of one page's area; the rest are 12–25% each.
  - **Rotation:** hero 0 to ±2°; others ±3 to ±7°; neighbours never rotate the same way.
  - **Overlap:** up to 12% of the smaller photo's area, never covering the central 60% of either photo (a stand-in for "don't cover faces").
  - **Margins:** 2.5 cm to the outer edge, 2.0 cm to the gutter (from the spine).
  - **Mounts:** each photo is held by either **4 photo corners** (black or gold-tinted paper triangles, 2.2 cm legs, `#141210` or `#B79A5E`) or **2 washi tape strips** (6 × 1.8 cm, at 30–45°, a muted colour at 85% opacity: `#C9B48E`, `#A7B8A0`, `#D3A9A0`). Don't mix the two on one photo.
  - Every photo has a 0.4 cm white border `#F3EEE4` and a 0.1 cm thickness, with a 1 mm contact shadow on the page.
  - Occasional extras (1 in 3 spreads): a handwritten date in white pencil `#E9E2D3` on the black page.
  - Build approach: precompute **8 hand-made layout templates** (by photo count and portrait/landscape mix), then jitter rotation and position ±1 cm per spread with a seed. This avoids a layout solver and always looks considered.

### TONIGHT: Album Room greybox, geometry spec

Build only: the room shell, armchair stand-in, reading table with cradle and album, side table with tumbler, fireplace with fire, shelf wall with 6 spines, window with backdrop. Everything as specified above. Primitives where no asset fits (a box chair is fine for tonight), Megascans for stone, wood and the view.

- Album open on spread 1 with **5 photos** using one template: hero landscape at the left page (24 × 16 cm, 1.5°), 4 smaller on the right page (12 × 9 cm and 9 × 12 cm, ±3–6°), corner mounts.
- Lighting baked with the preview platform disabled for the bake (agent notes), then Android preview set back for the screenshots.
- Set game mode and place a manager before any test (agent notes). The backdrop mesh, collision off.

How to judge it in a render (from the seated eye, 120 cm, facing forward, 100° FOV):
- [ ] The album is the brightest warm thing in the lower half of the view; the window is the brightest cool thing in the upper half.
- [ ] The fire is visible in peripheral vision on the right without turning the head; the shelf is off-screen left (you discover it by turning).
- [ ] Two depth layers are clearly visible through the window (near meadow and distant mountains).
- [ ] The album's 5 photos are each rotated, held by visible corners, and none is perfectly aligned with the page.
- [ ] The spine titles read from the chair in a 1:1 crop (turned 90° left).
- [ ] The scene is under the mobile budget: draw calls ≤ 150 and triangles ≤ 500k in view (architect to confirm the number).
- NEEDS HEADSET: chair-to-table distance, album tilt, whether the room scale (ceiling height) feels cozy or cavernous.

---

## 4. Infinite hallway

It should feel like **a long gallery at golden hour, not a corridor.** Corridors are about getting somewhere; galleries are about stopping. What makes the difference is rhythm, light falling in pools, and an end that dissolves into light instead of darkness.

Ranked ideas:
1. **Bays with skylights (TONIGHT).** The hallway is a series of identical **bays**, each with an overhead skylight dropping a pool of warm light on the floor and the frames. Light, shadow, light, shadow gives the rhythm.
2. **Window bays:** every 5th bay, one wall opens onto the meadow outside with a bench. This breaks the monotony and lets the eye rest.
3. **Time markers:** brass year numbers inlaid in the floor where a new year starts in the photos (chronological order). The hallway becomes a timeline you walk.
4. **Reflection:** a polished dark floor doubles the frames. Real planar reflections are too expensive on Quest, so fake it with a reflection capture and low roughness only.

### TONIGHT: hallway bays, geometry spec

- **Cross-section:** width **420 cm**, wall height 400 cm, a barrel or pitched ceiling rising to **520 cm**. Walls warm plaster `#E6DCCB`, roughness 0.9; a skirting board 15 cm `#5A4A3A`.
- **Bay:** length **360 cm**, separated by flat pilasters 30 wide × 8 deep, the same plaster colour, slightly darker `#D9CDB9`.
- **Frames:** one frame per wall per bay, **staggered** (left wall at bays 1, 2, 3…; right wall offset by half a bay), so you never face two frames squarely at once. Frame centre at **150 cm** height. Photo long edge 90 cm, a 10 cm mat `#F3EEE4`, a 4 cm oak frame `#8A6A4A` (or black `#1E1B18` for variety, 1 in 4), depth 4 cm, hanging 2 cm off the wall with a visible shadow.
- **Skylights:** one per bay, 180 × 120 cm in the ceiling, baked as a soft rectangle of 4500 K light (`#FFE3C2`) landing as a pool on the floor between the frames, and grazing the frames. Between skylights, the light drops to about 35%.
- **Floor:** dark polished stone or terrazzo `#3A3632`, roughness 0.25, one reflection capture per 3 bays. A runner rug 120 cm wide down the middle `#7A5A44` is optional; it gives the eye a line to follow.
- **Vanishing fog:** exponential height fog starting at **1200 cm**, fully dense by **4000 cm**, colour **warm ivory `#D9CFC0`** to match the light. The hallway disappears **into light**, which reads as "more to come", not "the end".
- **Infinite:** 12 bays as a ring of recycled segments (treadmill): as the player walks forward, the bay behind them moves to the front and receives the next photos. All bays are identical, so the bake works once.
- Window bay (every 5th): replace one wall's frame with a 300 × 260 cm window onto the meadow (a backdrop card, collision off) and a wooden bench 160 × 45 × 45 cm.

How to judge it in a render (standing eye, 165 cm, looking down the hallway):
- [ ] At least 5 pools of light visible, alternating light and shade.
- [ ] The far end is a warm, bright haze, never black.
- [ ] Frames on the left and right do not line up (staggered).
- [ ] The floor shows a soft smear of the light pools (reflection capture working).
- [ ] No frame appears to float: each has a visible wall shadow.
- NEEDS HEADSET: whether the 420 cm width feels generous or empty; walking speed versus the bay rhythm (interaction voice).

---

## 5. The first 30 seconds: the punch

The story in one sentence: **we start on a screen, and the screen breaks open into a world.** That is literally what MemoryRoom is about, so the opening shows it rather than tells it.

Ranked:
1. **Screen to space (TONIGHT).**
2. **Hand-held print:** you start in soft darkness holding one print in your hand. You turn it over, and the meadow grows out from behind it.
3. **Album from the shelf:** start in the Album Room, a book glows on the shelf, and you take it. Beautiful, but slower and less "space".

### TONIGHT: screen to space, beat sheet

| Time | What you see | Notes |
|---|---|---|
| 0–4 s | Near-black `#0B0C0E` (not pure black). A single rectangle at **200 cm**, 16:9, **90 × 51 cm**, with 2 cm rounded corners: a phone-like or laptop-like screen showing a still picture of the Meadow at Morning. It's flat, a bit too bright, very "screen". | The sound voice: faint birds coming from *behind* the screen. |
| 4–10 s | The rectangle **grows** in all directions over 5 s (ease in-out) until its edges pass the edge of your vision. Its content stops being a picture: it is the real 3D meadow, and we were looking through a window into it. | No flat image ever scales over your face: the rectangle is a portal (a stencil or a mask on the real scene), so parallax appears the moment you move your head. |
| 10–16 s | You are standing in the meadow at Morning. The clothesline is empty: only blank prints with their **backs** toward you (`#E9E2D3`). | |
| 16–24 s | A gust of wind runs along the line from left to right, and each print **flips** to show its photo as the wind reaches it (see section 6). | The first wow: things you own, in space. |
| 24–30 s | The print nearest to forward stays turned a little more toward you, 8° extra, and on its bottom border, in handwriting: **"Reach out and take me."** A small ink drawing of a hand. | Instructions are written in the world, on things. |

**Instructions without a tutorial box:** they are handwriting on paper, wherever the action belongs.
- On the first print's bottom border: "Reach out and take me."
- On the back of a print the first time you turn one over: "Let go and I'll find my way home."
- On the keeper's table tag the first time you see it: "Your photos, your sky, your music." Each tag later shows only its name.
- Each hint appears once, in ink `#2B2420`, cap height ≥ 1.3 cm at its reading distance, and disappears after the action is done.

How to judge it (a 4-frame storyboard at 0, 6, 12, 26 s):
- [ ] Frame 1 looks like a screen in the dark; nothing else visible.
- [ ] Frame 2: the rectangle covers about 60% of the view and its content has depth.
- [ ] Frame 3: the empty clothesline with backs facing the player.
- [ ] Frame 4: photos shown and the handwritten line readable on the nearest print.
- NEEDS HEADSET: the speed of the expansion (comfort), whether the dark start feels calm or worrying.

---

## 6. The loading moment (a folder is chosen; photos take seconds to decode)

Principle: **show the paper first, the picture later.** A blank print is a real thing that exists before the photo is "developed". So the slow part of loading becomes a beautiful part of the experience instead of popping.

Ranked:
1. **Blank backs, then flip (TONIGHT, Meadow):** the prints arrive immediately as blank backs and flip one by one as each photo is ready.
2. **Polaroid develop (Album Room):** photos are already on the pages, but each starts as a flat developing grey-blue `#3A4048` and fades to the image over 1.2 s when ready, exactly like an instant photo developing.
3. **Lights on ahead (Hallway):** the bays ahead stay dim with empty mats until their photos are ready; then the skylight pool for that bay brightens over 0.8 s.
4. **Gust carrying prints:** the prints fly from the bundle on the table to the line on a gust, tumbling like paper. The most dramatic, but more motion than needed; maybe later.

### TONIGHT: blank backs, then flip, spec

- The moment a bundle is chosen: the old prints flip to their backs (0.3 s each, a 40 ms stagger along the line), then unpeg and drop down out of sight behind the grass over 0.5 s, or simply stay as backs and get reused.
- New prints appear on the line **at once** as backs (`#E9E2D3`), using the right aspect ratio if known, otherwise 3:2 landscape, and adjust their size when the photo arrives (behind the flip, while the card is edge-on).
- **Flip:** when a photo's texture is ready, the print turns 180° about its vertical axis over **0.45 s** (ease-out), swapping the texture at the 90° (edge-on) point, so nothing ever pops in view.
- **Order:** in order of decode completion, but **at least 120 ms** between two flips, so it reads as a wave even if many finish at once. If more than 2 s pass with no flip, a small gust runs along the line (it tells the player "still coming" without a spinner).
- Sound: a soft paper flick per flip (sound voice).
- Never: a spinner, a progress bar, a black screen, a grey placeholder texture.

How to judge it (a 6-frame strip at 0.2 s steps during a load):
- [ ] No frame shows a photo that is half loaded, low resolution, or default grey.
- [ ] Each frame shows a mix: some backs, at most one or two prints mid-flip (edge-on), the rest photos.
- [ ] The flips progress along the line rather than at random.

---

## TONIGHT picks (summary)

1. **Meadow photos:** clothesline crescent at 300 cm, jute rope with 18 cm sag, 36 cm prints with Polaroid borders, wooden pegs, sway that travels along the line.
2. **Scene as menu:** a keeper's table (35° left, 120 cm) with print bundles (folders), 4 river stones (time of day), a firefly jar (particles), a radio knob (volume), postcards (switch space). Fallback panel: 0.88 opaque smoke, semibold text.
3. **Album Room:** a greybox per the layout above. Armchair, album on a 20° cradle at 50 cm, fire 220 cm right, shelf of album spines 250 cm left (folder menu), a 600 cm window onto green mountains.
4. **Hallway:** 360 cm bays with skylight pools, staggered frames at 150 cm, ivory fog from 12 m to 40 m, 12 recycled bays.
5. **First 30 seconds:** a screen in the dark grows into a portal to the meadow; handwritten hints on the prints themselves.
6. **Loading:** blank print backs, then a 0.45 s flip with the texture swapped edge-on, at least 120 ms between flips, a gust if nothing arrives for 2 s.

## Open questions for the other voices

- **Everyone:** seated or standing as the default posture? It sets every height here (rope, table, album). My proposal: Meadow and Hallway standing, Album Room seated, but the interaction voice owns this.
- **Interaction:** laser or hand reach for the table objects at 120 cm? I sized the labels for 120 cm; for hand reach the table moves to 55 cm and the labels shrink to 0.9 cm cap height.
- **Sound:** the radio as the music source in the world (music comes *from* it, spatialised) or just a volume control for ambient music? I would love the first.
- **Architect:** can the flip reveal hook into the decode-complete callback per photo, and can the clothesline span count be data-driven (number of photos → number of spans)?

## Table talk

Accepted moderator calls: standing in the Meadow and Hallway, seated in the Album Room. The album sits on a stand tilted 20°, 50 cm forward and 35 cm below the eyes, which replaces my 62 cm table. Table objects are used by laser or far pinch at 120 cm, and hover sound comes after 150 ms dwell.

**1. Loading: the cover becomes paper, and the architect's machine stays.** Keep `FMemoryRoomLoadFlowMachine` and its watchdogs exactly as they are; only the cover's look changes. A new CVar, `mr.LoadFlow.CoverStyle`, chooses it: 1 = prints (default for a folder reload inside the same space), 0 = dark. With prints, *Covering* means every visible print flips to its back (0.30 s, 40 ms stagger). *Clearing* swaps the photos while they are backs. *Revealing* is the per-photo flips. Nobody ever sees a pop, and the world never goes black.
What `MemoryPhotoActor.cpp` draws (new tunables must be declared in T0's header, since headers freeze after wave 0):
- Front quad as today. The photo is inset by a border drawn in the material: `BorderCm` = 2.0 on top and sides, `BorderBottomCm` = 6.0, colour `#F3EEE4`. The album uses 0.4 cm all round and the hallway uses 0 (the frame mesh provides the border there).
- Thickness: four thin edge quads (or one scaled cube behind the front), `ThicknessCm` = 0.35, colour `#D8CFBE`.
- Back face: a second quad facing away from the front, colour `#E9E2D3`, roughness 0.75. No texture; later it can carry a pencilled date.
- Flip: a yaw of 180° over 0.45 s with ease-out cubic. The texture swaps at 90°, when the print is edge-on. Backs-down (the reverse) takes 0.30 s. Flips are at least 120 ms apart. A new actor spawns *visible as a back* (scale 0.96 → 1.0 over 150 ms) instead of hidden until line :3297.
- The dark cover stays right for: (a) a space switch, because the pawn moves; (b) the first load at startup, which also becomes the dark start of my opening; (c) `CoverStyle` 0 as the kill switch; (d) more than 60 visible photos, since there are too many flips to read as a wave; (e) any watchdog timeout, where the machine falls back to the dark reveal.

**2. Album Room: unbaked tonight, as the architect proposes.** A separate baked map is not worth the risk tonight: four of today's lessons came from new maps, and the manager and texture cache would die on OpenLevel.
- What the room loses without a bake: contact shadows and ambient occlusion (furniture floats), bounce (the warm fire light never fills the shadow side), the cool window pool on the floor, and the warm-inside / cool-outside contrast. It also sits 500 m below the Meadow, outside the volumetric lightmap, so indirect light there is likely flat or black. The editor agent should check that in a play-session render.
- Minimum recipe for the unbaked route:
  - The fire's movable point light (no shadow, 600 cm, flicker ±12%). The architect's `LinearColor(r=1.0,g=0.55,b=0.25)` is right.
  - A second movable light: a cool, low fill from the window (6000 K, about 15% of the fire's intensity, 900 cm, no shadow). Without it the room's front is black.
  - Blob contact-shadow quads (the interaction voice's shadow, 0.35 opacity) under the chair, table, stand and side table.
  - A lightly emissive backdrop (SM_BackgroundView, if it looks like mountains; otherwise a curved card) so the window reads as daylight.
  - No glass pane (translucent is costly on Quest): log pillars as mullions over an open frame.
  - Pack textures capped at 1024 through the Android override, the three 8K atlases first. The pack has no furniture or fireplace (cabin-inventory.md), so those are built from primitives with pack wood and rock materials.
- Minimum recipe for the later baked route (the architect's Level Instance path):
  - Static lights: fire point (2200 K), reading lamp (2900 K), window rect (6000 K), plus a static skylight for bounce.
  - Lightmaps 128 on walls and floor, 64 on props.
  - The same movable flicker light layered on top.
  - Disable the preview platform before the bake (agent notes).

**3. Tonight's cut, by wow per hour:**
1. **The print look plus the flip reveal.** One file, and it upgrades every photo in every space.
2. **Clothesline.**
   - From code: a `Clothesline` layout that replaces the helix. It reads anchor points from tagged posts and computes slots along each span: sag, prints facing spawn with yaw only, a 10 cm gap, and pages of 15 photos.
   - From code: the photo actor pivots at its top edge and runs a sine sway with a phase that travels along the line.
   - From code: two peg cubes per print, as photo actor components.
   - From code: the rope as segmented cylinders through the peg points, so it sags with the load.
   - From the editor: the 4 posts (or trees), tagged `ClotheslineAnchor`, placed with keyword rotators and traced against the landscape only, then a re-bake of the Meadow views.
3. **The opening.** Tonight that is a dark start, then the flip wave. The portal rectangle comes later.
4. **Album Room greybox** (T6).
5. **Keeper's table.** Tonight only the lantern for time of day and the bundles in a crate for folders.
6. **Hallway restyle.** Drop this first, then the jar, radio and postcards, then the portal.

**4. What each voice gives my proposal:**
- **Interaction:** "lantern = time of day" beats my four stones: one object, discrete cycling, fewer props. I adopt it, and the stones move to later. Their empty album slot becomes a faint `#2A2622` rectangle with the corner mounts left behind, the way a real album looks when a photo is taken out. Their contact shadow is my "nothing floats" proof in every space.
- **Sound:** sync the fire. The crackle pops drive a +20% spike in the flicker light, so sound and light share one fire. Their timing question, answered: flip 450 ms, backs-down 300 ms, return 700 ms, throw unfurl 700 ms, album open 700 ms (this matches #10). The shimmer is located at the clothesline.
- **Architect:** the kill switches and the dark cover make my flip safe to ship, and the frozen headers mean my tunables go into T0. Their first-run paper cards stay, but they stand in a small wooden plant-label stake 90 cm ahead instead of floating, with ink `#2B2420` on `#F3EEE4`. On glass, their floor is BodyAlpha ≥ 0.55; my proposed default is 0.85 over the bright Meadow, and the 7:1 contrast check on the render decides.
