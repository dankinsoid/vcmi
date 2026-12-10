# Seasonal obstacle twins in H3 data

Checked 2026-12-10 on H3bitmap.lod OBJECTS.TXT (terrain field = 5th column, rightmost bit dirt; blocked mask = 2nd column).

- Same type, same footprint, snow-only twin exists for: mountains (most of 26), pine trees AVLPNTR0-7 ↔ AVLSNTR0-7 (6 and 7 swapped), rocks, outcrops, stumps, most shrubs, some craters.
- Oaks: summer AVLSPTR0-8 (grass, swamp) ↔ autumn AVLAUTR0-7 (grass, dirt), exact footprint pairs for every mask. No snow oak; every oak footprint has a snow pine or dead vegetation picture.
- Of 473 grass/dirt/rough pictures of static obstacle types, nearly all have some snow-only picture with the same blocked mask. Gaps: 4 of 6 lakes, canyon, a few craters and mountains.
- A picture swap at the same anchor keeps the blocked tiles exactly, so a season can swap pictures and the next summer can restore the original pictures.
