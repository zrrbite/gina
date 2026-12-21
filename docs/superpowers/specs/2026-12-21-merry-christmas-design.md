# Merry Christmas in the sky: design

2026-12-21. A short design for a small change.

## Why

Martin, on the morning of 21 December: "if you can write Merry Christmas in
christmassy letters on the sky of the background of the screensaver and
elsewhere it fits, that'd be great. get it on the Pi when you can".

## Goals

- The Christmas screensaver's sky says MERRY over CHRISTMAS in the big font
  (the one the sizes and MUSIC's names use), each word's letters red and
  green in turn, starting red, with snow lying on top of them.
- Elsewhere it fits: the banner's garland, on every screen, has "Merry
  Christmas" in its middle in the same red and green, when there is room
  for garland either side.
- Both through the Christmas season up to 26 December. From the 27th the
  New Year has the sky, with its fireworks, and neither shows.

## Non-goals

- "Happy New Year" in their place from the 27th: not asked, and easy later.
- Words in skies too small for them, such as the brew screen's.

## Approaches

1. **A backdrop on the sky, behind the scene.** Chosen. The words are
   painted into the sky before the scene is drawn but don't count as the
   screen's own, so the scene's actors pass in front: Santa and his
   stardust, and on Christmas Eve the star's rings of light. They
   sit clear of the star's rays even at their longest, in the flare, so the
   star never dims for them.
2. As the screen's own, like the line that says what wakes it. Everything
   would keep clear of them, and Santa would dive through wormholes past
   them in most crossings, since he flies at any height from the top down
   to the trees. Wormholes are for what must stay readable; a greeting in
   the sky is scenery.
3. Letters of fairy lights, a bulb a pixel. More festive close up, but
   twice the rows for the same letters, and harder to read across the
   kitchen.

## Decided along the way (my calls)

- The big font at scale 1 (four rows a line), or 2 when the sky has room
  (a big terminal). MERRY is centred over CHRISTMAS, and the pair is
  centred in the sky right of the star's reach. MERRY's snow is on row 4,
  two rows under the line that says what wakes the screen. With no room
  for them (at 30 rows, narrower than about 95 columns), there are no words
  and the scene is as before.
- The snow on a letter: a white lower half block over each column whose top
  pixel is lit.
- The far stars don't twinkle in the words' box, between the letters or in
  their holes, so the words read clean.
- The snow falls behind the letters, and through the gaps between them.
  Seen on the screen, flakes in front punched holes in the letters, and the
  words no longer read whole.
- The garland's words: "Merry Christmas", a space either side, with at
  least a bauble's spacing of garland either side; with less room, the
  garland as before.
