/* Inside the houses. Every house on the map can be walked into, and its room
 * is as large as the house is from outside. All rooms lie on one map of their
 * own, Z_ROOMS, each so far from the next that one is never seen from
 * another. Going in and out is stepping over the sill: door_way() says where
 * that comes out. Upper floors are rooms of their own, over the same walls;
 * stairs lead there. The towers are round inside as outside, and from their
 * lamp room one stands high over the land itself (perch). */
#ifndef VW_ROOMS_H
#define VW_ROOMS_H

/* ---------- furniture ---------- */
/* Each piece is a few boxes. From above (art.h) and in third-person (solid.h) they are painted from this one list, so it is
 * the same piece in both. x, y: the middle of a box in pixels from the prop's foot, less y is further back; w, d: half its
 * width and depth; h0, h1: from how high to how high. In order from the back to the front and from below upwards. */
enum { BM_WOOD, BM_PLAIN, BM_STONE, BM_BOOKS, BM_JARS, BM_FIRE, BM_LEAF, BM_STEEL, BM_CLOTH, BM_ROUND };
typedef struct { u8 kind, vars, mat; float x, y, w, d, h0, h1; u32 col; } Bit;        /* vars: a bit for each variant that has it */
#define C3(r, g, b) (0xFF000000u | (u32)(r) << 16 | (u32)(g) << 8 | (u32)(b))
#define OAK C3(172, 122, 78)
#define DARK C3(120, 80, 56)
#define STONE C3(170, 164, 170)
#define IRON C3(96, 92, 112)
#define ALLV 15
static const Bit BITS[] = {
    /* tables: 0 laid for supper, 1 for work, 2 with a candle and a bowl, 3 with a map or a book open on it */
    {PR_TABLE, ALLV, BM_WOOD, -19, -23, 2, 2, 0, 15, DARK}, {PR_TABLE, ALLV, BM_WOOD, 19, -23, 2, 2, 0, 15, DARK}, {PR_TABLE, ALLV, BM_WOOD, -19, -4, 2, 2, 0, 15, DARK}, {PR_TABLE, ALLV, BM_WOOD, 19, -4, 2, 2, 0, 15, DARK},
    {PR_TABLE, ALLV, BM_WOOD, 0, -13, 23, 13, 15, 18, OAK},
    {PR_TABLE, 1, BM_PLAIN, -13, -16, 4, 4, 18, 19, C3(240, 232, 214)}, {PR_TABLE, 1, BM_PLAIN, 13, -10, 4, 4, 18, 19, C3(240, 232, 214)}, {PR_TABLE, 1, BM_CLOTH, 0, -14, 7, 4, 18, 23, C3(214, 158, 92)}, {PR_TABLE, 1, BM_STEEL, 10, -20, 2, 2, 18, 23, C3(196, 122, 84)}, {PR_TABLE, 1, BM_STEEL, -8, -7, 2, 2, 18, 22, C3(150, 176, 190)},
    {PR_TABLE, 2, BM_WOOD, -11, -15, 8, 5, 18, 21, C3(196, 150, 100)}, {PR_TABLE, 2, BM_STEEL, 4, -18, 5, 2, 18, 20, C3(190, 196, 210)}, {PR_TABLE, 2, BM_CLOTH, 14, -12, 5, 6, 18, 22, C3(120, 146, 176)}, {PR_TABLE, 2, BM_WOOD, 2, -7, 6, 1.5f, 18, 20, DARK},
    {PR_TABLE, 4, BM_PLAIN, -10, -15, 1.6f, 1.6f, 18, 26, C3(248, 240, 214)}, {PR_TABLE, 4, BM_FIRE, -10, -15, 1.4f, 1.4f, 26, 30, C3(255, 255, 255)}, {PR_TABLE, 4, BM_CLOTH, 7, -12, 6, 5, 18, 22, C3(150, 108, 74)}, {PR_TABLE, 4, BM_CLOTH, 7, -12, 4, 3.4f, 22, 25, C3(220, 96, 74)},
    {PR_TABLE, 8, BM_PLAIN, -2, -13, 13, 8, 18, 18.6f, C3(238, 224, 186)}, {PR_TABLE, 8, BM_PLAIN, 4, -14, 4, 3, 18.6f, 19, C3(146, 176, 150)}, {PR_TABLE, 8, BM_BOOKS, 17, -17, 4, 3.5f, 18, 24, C3(255, 255, 255)}, {PR_TABLE, 8, BM_STEEL, -17, -8, 1.6f, 1.6f, 18, 22, C3(60, 70, 110)},
    {PR_STOOL, ALLV, BM_WOOD, -4, -9, 1.2f, 1.2f, 0, 9, DARK}, {PR_STOOL, ALLV, BM_WOOD, 4, -9, 1.2f, 1.2f, 0, 9, DARK}, {PR_STOOL, ALLV, BM_WOOD, -4, -2, 1.2f, 1.2f, 0, 9, DARK}, {PR_STOOL, ALLV, BM_WOOD, 4, -2, 1.2f, 1.2f, 0, 9, DARK}, {PR_STOOL, ALLV, BM_WOOD, 0, -6, 6, 5.5f, 9, 11, OAK},
    /* a bed, its head to the wall, with the cover in one of four colours */
    {PR_BED, ALLV, BM_WOOD, -8, -44, 14, 2, 0, 24, DARK}, {PR_BED, ALLV, BM_WOOD, -8, -23, 13, 20, 0, 9, OAK}, {PR_BED, ALLV, BM_CLOTH, -8, -23, 12, 19, 9, 13, C3(240, 234, 220)}, {PR_BED, ALLV, BM_CLOTH, -8, -36, 9, 4.5f, 13, 17, C3(252, 248, 240)},
    {PR_BED, 1, BM_CLOTH, -8, -16, 12.6f, 13, 12, 15, C3(176, 74, 72)}, {PR_BED, 2, BM_CLOTH, -8, -16, 12.6f, 13, 12, 15, C3(82, 116, 160)}, {PR_BED, 4, BM_CLOTH, -8, -16, 12.6f, 13, 12, 15, C3(96, 140, 104)}, {PR_BED, 8, BM_CLOTH, -8, -16, 12.6f, 13, 12, 15, C3(208, 164, 84)},
    {PR_BED, ALLV, BM_WOOD, -8, -2, 14, 1.6f, 0, 14, DARK},
    /* shelves against the wall: 0 books, 1 jars and bottles, 2 tools and weapons, 3 rolls of cloth */
    {PR_SHELF, ALLV, BM_WOOD, 0, -10, 23, 6, 0, 62, C3(112, 74, 52)}, {PR_SHELF, 1, BM_BOOKS, 0, -3.8f, 21, 0.8f, 6, 58, C3(255, 255, 255)}, {PR_SHELF, 2, BM_JARS, 0, -3.8f, 21, 0.8f, 6, 58, C3(255, 255, 255)},
    {PR_SHELF, 4, BM_STEEL, -14, -3.6f, 1.4f, 0.8f, 10, 54, C3(206, 214, 228)}, {PR_SHELF, 4, BM_WOOD, -14, -3.4f, 5, 1, 16, 19, C3(196, 150, 76)}, {PR_SHELF, 4, BM_STEEL, -4, -3.6f, 1.2f, 0.8f, 14, 50, C3(190, 200, 214)}, {PR_SHELF, 4, BM_STEEL, -4, -3.2f, 5, 1, 42, 50, C3(170, 178, 196)}, {PR_SHELF, 4, BM_WOOD, 10, -3.6f, 9, 1, 16, 46, C3(150, 64, 60)}, {PR_SHELF, 4, BM_STEEL, 10, -2.8f, 3, 1, 28, 34, C3(236, 200, 110)},
    {PR_SHELF, 8, BM_CLOTH, 0, -3.8f, 20, 1.2f, 8, 16, C3(176, 84, 84)}, {PR_SHELF, 8, BM_CLOTH, 0, -3.8f, 20, 1.2f, 18, 26, C3(92, 128, 170)}, {PR_SHELF, 8, BM_CLOTH, 0, -3.8f, 20, 1.2f, 30, 38, C3(218, 178, 96)}, {PR_SHELF, 8, BM_CLOTH, 0, -3.8f, 20, 1.2f, 42, 50, C3(110, 150, 112)},
    /* a counter: 0 bottles, 1 cloth, 2 tools, 3 bread and cups. They stand side by side as one */
    {PR_COUNTER, ALLV, BM_WOOD, 0, -8, 24, 7, 0, 19, C3(150, 102, 66)}, {PR_COUNTER, ALLV, BM_WOOD, 0, -8, 24, 8, 19, 22, C3(196, 146, 96)},
    {PR_COUNTER, 1, BM_STEEL, -12, -9, 2.4f, 2.4f, 22, 31, C3(196, 88, 84)}, {PR_COUNTER, 1, BM_STEEL, -4, -10, 2.2f, 2.2f, 22, 29, C3(96, 160, 130)}, {PR_COUNTER, 1, BM_STEEL, 11, -9, 3, 3, 22, 28, C3(100, 134, 190)},
    {PR_COUNTER, 2, BM_CLOTH, -8, -9, 9, 4, 22, 27, C3(96, 128, 172)}, {PR_COUNTER, 2, BM_CLOTH, 12, -8, 6, 4, 22, 25, C3(206, 160, 84)},
    {PR_COUNTER, 4, BM_STEEL, -8, -9, 10, 1.6f, 22, 24, C3(206, 214, 228)}, {PR_COUNTER, 4, BM_WOOD, 12, -8, 3, 3, 22, 28, DARK},
    {PR_COUNTER, 8, BM_CLOTH, -10, -9, 6, 3.6f, 22, 27, C3(216, 160, 92)}, {PR_COUNTER, 8, BM_STEEL, 5, -9, 2.4f, 2.4f, 22, 28, C3(196, 122, 84)}, {PR_COUNTER, 8, BM_STEEL, 13, -7, 2.4f, 2.4f, 22, 28, C3(150, 176, 190)},
    /* a hearth, with its chimney up to the roof; 2 and 3 are the forge */
    {PR_HEARTH, ALLV, BM_STONE, 0, -15, 21, 8, 48, 116, STONE}, {PR_HEARTH, ALLV, BM_STONE, 0, -20, 33, 4, 0, 40, C3(78, 66, 72)}, {PR_HEARTH, ALLV, BM_STONE, -27, -13, 7, 12, 0, 40, STONE}, {PR_HEARTH, ALLV, BM_STONE, 27, -13, 7, 12, 0, 40, STONE},
    {PR_HEARTH, ALLV, BM_STONE, 0, -13, 20, 11, 0, 4, C3(110, 98, 100)}, {PR_HEARTH, ALLV, BM_WOOD, 0, -11, 11, 2.4f, 4, 8, DARK}, {PR_HEARTH, ALLV, BM_FIRE, 0, -13, 13, 0.8f, 6, 28, C3(255, 255, 255)},
    {PR_HEARTH, 3, BM_WOOD, 0, -12, 37, 14, 40, 46, DARK}, {PR_HEARTH, 12, BM_STONE, 0, -12, 36, 13, 40, 50, C3(130, 124, 134)}, {PR_HEARTH, 1, BM_STEEL, -20, -8, 3, 3, 46, 54, C3(214, 150, 90)}, {PR_HEARTH, 1, BM_PLAIN, 18, -8, 2, 2, 46, 56, C3(248, 240, 214)}, {PR_HEARTH, 2, BM_CLOTH, 6, -8, 5, 3, 46, 54, C3(96, 134, 170)},
    {PR_ANVIL, 5, BM_WOOD, 0, -7, 7, 6, 0, 11, DARK}, {PR_ANVIL, 5, BM_STEEL, 0, -7, 4, 3, 11, 17, C3(110, 110, 128)}, {PR_ANVIL, 5, BM_STEEL, 0, -7, 12, 4, 17, 23, C3(142, 144, 164)},
    {PR_ANVIL, 10, BM_WOOD, 0, -7, 9, 7, 0, 15, C3(140, 96, 62)}, {PR_ANVIL, 10, BM_PLAIN, 0, -7, 7.6f, 5.6f, 15, 15.6f, C3(86, 134, 170)},       /* the trough beside it */
    {PR_CHEST, ALLV, BM_WOOD, 0, -8, 13, 7, 0, 11, C3(150, 98, 62)}, {PR_CHEST, ALLV, BM_WOOD, 0, -8, 13.4f, 7.4f, 11, 17, C3(172, 116, 72)}, {PR_CHEST, ALLV, BM_STEEL, 0, -0.6f, 2, 0.6f, 7, 13, C3(236, 200, 110)},
    {PR_PLANT, ALLV, BM_PLAIN, 0, -6, 5, 5, 0, 11, C3(190, 104, 78)}, {PR_PLANT, ALLV, BM_LEAF, 0, -6, 9, 9, 10, 30, C3(255, 255, 255)},
    /* stairs up through the ceiling, the well they come up in, with a rail round it, and a ladder to a hatch */
    {PR_STAIRS, 13, BM_PLAIN, 0, -38, 24, 13, 116.6f, 117.6f, C3(26, 20, 26)},
    /* (in the halls they go up to a doorway in the wall) */
    {PR_STAIRS, 2, BM_PLAIN, 0, -44.2f, 18, 0.4f, 112, 164, C3(20, 16, 18)}, {PR_STAIRS, 2, BM_WOOD, -19.5f, -43.2f, 2.4f, 1.8f, 112, 168, DARK}, {PR_STAIRS, 2, BM_WOOD, 19.5f, -43.2f, 2.4f, 1.8f, 112, 168, DARK}, {PR_STAIRS, 2, BM_WOOD, 0, -43.0f, 25, 2.2f, 164, 170, OAK},
    {PR_STAIRS, ALLV, BM_WOOD, 0, -43.0f, 20, 3.3f, 0, 110, C3(114, 74, 50)}, {PR_STAIRS, ALLV, BM_PLAIN, 0, -42.7f, 21, 3.9f, 110, 112, C3(206, 158, 108)}, {PR_STAIRS, ALLV, BM_WOOD, 0, -36.4f, 20, 3.3f, 0, 94, C3(120, 79, 53)}, {PR_STAIRS, ALLV, BM_PLAIN, 0, -36.1f, 21, 3.9f, 94, 96, C3(206, 158, 108)}, {PR_STAIRS, ALLV, BM_WOOD, 0, -29.8f, 20, 3.3f, 0, 78, C3(126, 84, 56)}, {PR_STAIRS, ALLV, BM_PLAIN, 0, -29.5f, 21, 3.9f, 78, 80, C3(206, 158, 108)}, {PR_STAIRS, ALLV, BM_WOOD, 0, -23.2f, 20, 3.3f, 0, 62, C3(132, 89, 59)}, {PR_STAIRS, ALLV, BM_PLAIN, 0, -22.9f, 21, 3.9f, 62, 64, C3(206, 158, 108)}, {PR_STAIRS, ALLV, BM_WOOD, 0, -16.6f, 20, 3.3f, 0, 46, C3(138, 94, 62)}, {PR_STAIRS, ALLV, BM_PLAIN, 0, -16.3f, 21, 3.9f, 46, 48, C3(206, 158, 108)}, {PR_STAIRS, ALLV, BM_WOOD, 0, -10.0f, 20, 3.3f, 0, 30, C3(144, 99, 65)}, {PR_STAIRS, ALLV, BM_PLAIN, 0, -9.7f, 21, 3.9f, 30, 32, C3(206, 158, 108)}, {PR_STAIRS, ALLV, BM_WOOD, 0, -3.4f, 20, 3.3f, 0, 14, C3(150, 104, 68)}, {PR_STAIRS, ALLV, BM_PLAIN, 0, -3.1f, 21, 3.9f, 14, 16, C3(206, 158, 108)}, {PR_STAIRS, ALLV, BM_WOOD, -21, -29.8f, 1.2f, 1.2f, 80, 98, DARK}, {PR_STAIRS, ALLV, BM_WOOD, 21, -29.8f, 1.2f, 1.2f, 80, 98, DARK}, {PR_STAIRS, ALLV, BM_WOOD, -21, -16.6f, 1.2f, 1.2f, 48, 66, DARK}, {PR_STAIRS, ALLV, BM_WOOD, 21, -16.6f, 1.2f, 1.2f, 48, 66, DARK}, {PR_STAIRS, ALLV, BM_WOOD, -21, -3.4f, 1.2f, 1.2f, 16, 34, DARK}, {PR_STAIRS, ALLV, BM_WOOD, 21, -3.4f, 1.2f, 1.2f, 16, 34, DARK},
    {PR_STAIRWELL, ALLV, BM_PLAIN, 0, -23, 22, 22, 0, 0.5f, C3(30, 24, 30)}, {PR_STAIRWELL, 8, BM_PLAIN, 0, -23, 22, 22, 1.4f, 2.0f, C3(62, 128, 150)},      /* (or full of the sea) */
    {PR_STAIRWELL, ALLV, BM_WOOD, 0, -29.6f, 20, 3, 0.5f, 0.8f, C3(55, 39, 24)}, {PR_STAIRWELL, ALLV, BM_WOOD, 0, -23.2f, 20, 3, 0.5f, 0.9f, C3(84, 59, 38)}, {PR_STAIRWELL, ALLV, BM_WOOD, 0, -16.8f, 20, 3, 0.5f, 1.0f, C3(113, 80, 51)}, {PR_STAIRWELL, ALLV, BM_WOOD, 0, -10.4f, 20, 3, 0.5f, 1.1f, C3(142, 101, 64)}, {PR_STAIRWELL, ALLV, BM_WOOD, 0, -4.0f, 20, 3, 0.5f, 1.2f, C3(172, 122, 78)}, {PR_STAIRWELL, ALLV, BM_WOOD, 0, -46, 24, 1.4f, 22, 25, DARK}, {PR_STAIRWELL, ALLV, BM_WOOD, -23, -46, 1.4f, 1.4f, 0, 22, OAK}, {PR_STAIRWELL, ALLV, BM_WOOD, -8, -46, 1.4f, 1.4f, 0, 22, OAK}, {PR_STAIRWELL, ALLV, BM_WOOD, 8, -46, 1.4f, 1.4f, 0, 22, OAK}, {PR_STAIRWELL, ALLV, BM_WOOD, 23, -46, 1.4f, 1.4f, 0, 22, OAK}, {PR_STAIRWELL, ALLV, BM_WOOD, -23, -24, 1.4f, 22, 22, 25, DARK}, {PR_STAIRWELL, ALLV, BM_WOOD, 23, -24, 1.4f, 22, 22, 25, DARK}, {PR_STAIRWELL, ALLV, BM_WOOD, -23, -24, 1.4f, 1.4f, 0, 22, OAK}, {PR_STAIRWELL, ALLV, BM_WOOD, 23, -24, 1.4f, 1.4f, 0, 22, OAK}, {PR_STAIRWELL, ALLV, BM_WOOD, -23, -3, 1.8f, 1.8f, 0, 28, OAK}, {PR_STAIRWELL, ALLV, BM_WOOD, 23, -3, 1.8f, 1.8f, 0, 28, OAK},
    {PR_LADDER, ALLV, BM_PLAIN, 0, -8, 13, 11, 116.6f, 117.6f, C3(150, 190, 220)}, {PR_LADDER, ALLV, BM_WOOD, 0, -9, 8, 1, 10, 12, OAK}, {PR_LADDER, ALLV, BM_WOOD, 0, -9, 8, 1, 23, 25, OAK}, {PR_LADDER, ALLV, BM_WOOD, 0, -9, 8, 1, 36, 38, OAK}, {PR_LADDER, ALLV, BM_WOOD, 0, -9, 8, 1, 49, 51, OAK}, {PR_LADDER, ALLV, BM_WOOD, 0, -9, 8, 1, 62, 64, OAK}, {PR_LADDER, ALLV, BM_WOOD, 0, -9, 8, 1, 75, 77, OAK}, {PR_LADDER, ALLV, BM_WOOD, 0, -9, 8, 1, 88, 90, OAK}, {PR_LADDER, ALLV, BM_WOOD, 0, -9, 8, 1, 101, 103, OAK}, {PR_LADDER, ALLV, BM_WOOD, -8, -9, 1.6f, 1.6f, 0, 117, DARK}, {PR_LADDER, ALLV, BM_WOOD, 8, -9, 1.6f, 1.6f, 0, 117, DARK},
    {PR_CANDLE, ALLV, BM_STEEL, 0, -5, 5, 4, 0, 2, IRON}, {PR_CANDLE, ALLV, BM_STEEL, 0, -5, 1, 1, 2, 38, IRON}, {PR_CANDLE, ALLV, BM_STEEL, 0, -5, 8, 1.4f, 38, 40, IRON}, {PR_CANDLE, ALLV, BM_PLAIN, -6.4f, -5, 1.4f, 1.4f, 40, 47, C3(248, 240, 214)}, {PR_CANDLE, ALLV, BM_PLAIN, 0, -5, 1.4f, 1.4f, 40, 49, C3(248, 240, 214)}, {PR_CANDLE, ALLV, BM_PLAIN, 6.4f, -5, 1.4f, 1.4f, 40, 47, C3(248, 240, 214)},
    {PR_CANDLE, ALLV, BM_FIRE, -6.4f, -5, 1.2f, 1.2f, 47, 51, C3(255, 255, 255)}, {PR_CANDLE, ALLV, BM_FIRE, 0, -5, 1.2f, 1.2f, 49, 53, C3(255, 255, 255)}, {PR_CANDLE, ALLV, BM_FIRE, 6.4f, -5, 1.2f, 1.2f, 47, 51, C3(255, 255, 255)},
    /* in the windmill: the stones that grind, sacks of flour, and the wheels that the sails turn */
    {PR_MILLSTONE, ALLV, BM_WOOD, 0, -15, 19, 14, 0, 10, DARK}, {PR_MILLSTONE, ALLV, BM_ROUND, 0, -15, 14, 14, 10, 17, C3(150, 146, 152)}, {PR_MILLSTONE, ALLV, BM_ROUND, 0, -15, 13, 13, 18, 25, C3(184, 178, 180)}, {PR_MILLSTONE, ALLV, BM_WOOD, 0, -15, 2.4f, 2.4f, 25, 117, OAK}, {PR_MILLSTONE, ALLV, BM_CLOTH, 14, -6, 4, 4, 10, 15, C3(238, 226, 196)},
    {PR_SACK, ALLV, BM_CLOTH, -4, -9, 6, 5, 0, 13, C3(214, 190, 146)}, {PR_SACK, ALLV, BM_CLOTH, -4, -9, 3, 2.6f, 13, 16, C3(196, 168, 120)}, {PR_SACK, ALLV, BM_CLOTH, 5, -5, 6, 5, 0, 12, C3(226, 204, 162)}, {PR_SACK, ALLV, BM_CLOTH, 5, -5, 3, 2.6f, 12, 15, C3(204, 178, 130)},
    {PR_GEAR, ALLV, BM_WOOD, 0, -13, 3.4f, 3.4f, 0, 117, OAK}, {PR_GEAR, ALLV, BM_ROUND, 0, -13, 9, 9, 14, 20, C3(150, 104, 66)}, {PR_GEAR, ALLV, BM_ROUND, 0, -13, 21, 21, 66, 72, C3(172, 122, 78)}, {PR_GEAR, ALLV, BM_STEEL, 0, -13, 5, 5, 72, 76, C3(110, 110, 128)},
};
#undef OAK
#undef DARK
#undef STONE
#undef IRON
#undef ALLV
static inline int is_furniture(int kind) { return kind >= PR_TABLE && kind <= PR_LADDER; }

/* ---------- plans ---------- */
/* A letter is the foot of a piece, one row to a tile, the wall to the north above the first row and the door in the middle of the
 * last. Nothing stands on the way in. S: the foot of the stairs up; what they come up in is set there on the floor above, so
 * that floor keeps free what lies round it. */
static const struct { char c; u8 kind, var, bw, bh; } PIECE[] = {
    {'a', PR_TABLE, 0, 3, 2}, {'b', PR_TABLE, 1, 3, 2}, {'c', PR_TABLE, 2, 3, 2}, {'d', PR_TABLE, 3, 3, 2}, {'s', PR_STOOL, 0, 0, 0}, {'e', PR_BED, 0, 2, 3},
    {'B', PR_SHELF, 0, 3, 1}, {'J', PR_SHELF, 1, 3, 1}, {'W', PR_SHELF, 2, 3, 1}, {'C', PR_SHELF, 3, 3, 1}, {'K', PR_COUNTER, 0, 3, 1}, {'L', PR_COUNTER, 1, 3, 1}, {'M', PR_COUNTER, 2, 3, 1}, {'N', PR_COUNTER, 3, 3, 1},
    {'H', PR_HEARTH, 0, 5, 2}, {'I', PR_HEARTH, 1, 5, 2}, {'F', PR_HEARTH, 2, 5, 2}, {'A', PR_ANVIL, 0, 1, 1}, {'T', PR_ANVIL, 1, 1, 1}, {'h', PR_CHEST, 0, 1, 1}, {'p', PR_PLANT, 0, 1, 1}, {'Q', PR_MILLSTONE, 0, 3, 2}, {'k', PR_SACK, 0, 1, 1}, {'G', PR_GEAR, 0, 1, 1}, {'i', PR_CANDLE, 0, 1, 1}, {'x', PR_CRATE, 0, 1, 1}, {'y', PR_CRATE, 1, 1, 1},
};
enum { PL_FAMILY, PL_CRAFT, PL_STUDY, PL_STORE, PL_HALL, PL_SHORE, PL_SMITHY, PL_INN, PL_BEACON, PL_MILL, PL_LIGHT, PL_LOFT, PL_GEARS, PL_UP1, PL_UP2, PL_UP_SMITHY, PL_UP_INN, PL_UP_INN2, NPLANS };
typedef struct { u8 w, h, rug[4]; const char *row[15]; } Plan;     /* rug: x, y, width, height */
static const Plan PLANS[NPLANS] = {
    [PL_FAMILY] = {17, 11, {3, 5, 5, 3}, {
        ".J...............",
        "........H......i.",
        "............S....",
        "..............se.",
        ".................",
        "...1.............",
        "..........s...s..",
        "............a....",
        ".h.........s.s...",
        ".................",
        ".p............p.."}},
    [PL_CRAFT] = {17, 11, {6, 4, 5, 3}, {
        ".C...C......B....",
        "................p",
        ".........S.......",
        "..............e..",
        "..b.....1........",
        "....s............",
        ".................",
        "..b...........c..",
        "....s.......s...s",
        "y................",
        "xy............i.."}},
    [PL_STUDY] = {17, 11, {5, 2, 7, 3}, {
        "p.B...B...B.....p",
        ".................",
        "........1.....S..",
        "............2....",
        "...s.........s...",
        "...d.........d...",
        "...s.........s...",
        ".................",
        "...d.........d...",
        "i..s.........s..i",
        "................."}},
    [PL_STORE] = {17, 11, {5, 6, 7, 3}, {
        ".J...C...J.......",
        ".................",
        "........1....S..y",
        "p...K..L..K......",
        ".................",
        "..............2..",
        ".b...............",
        ".................",
        "...............h.",
        "x................",
        "yx.............p."}},
    [PL_HALL] = {17, 11, {5, 6, 7, 3}, {
        ".................",
        "..W.....I........",
        "..............S..",
        ".................",
        ".s.............s.",
        "..a.....1.....d..",
        ".s.s.........s.s.",
        ".................",
        "..e...........e..",
        ".................",
        "h...............h"}},
    [PL_SHORE] = {17, 11, {9, 5, 5, 3}, {
        "............J....",
        "...H............p",
        "........S........",
        ".................",
        "...........1.....",
        "..s.s............",
        "...a.............",
        "..s.s..........e.",
        ".................",
        "xy.............h.",
        "y................"}},
    [PL_SMITHY] = {21, 13, {8, 9, 5, 2}, {
        ".......W...W......J..",
        "..F..................",
        "..............S......",
        "..........1..........",
        "..T...M..M..M..M.....",
        "...A.................",
        ".....2...............",
        ".................b...",
        ".................s...",
        ".xy.................h",
        "x...................y",
        "...................xy",
        "p...................p"}},
    [PL_INN] = {27, 15, {9, 6, 9, 5}, {
        ".J...J.....................",
        ".............H....B...B....",
        ".1.......................S.",
        "N..N..N....................",
        "...........................",
        "...........................",
        "..............s.......s....",
        "p..s...s..............a....",
        "....a...............s...s..",
        "..s...s..............2.....",
        "......................s....",
        "...s..................d....",
        "....c..s............s...s..",
        "..s........................",
        "i.p.....................p.i"}},
    [PL_BEACON] = {9, 9, {3, 4, 3, 3}, {
        ".........",
        ".........",
        "x...S...i",
        ".........",
        ".........",
        ".........",
        ".a.......",
        ".......h.",
        "........."}},
    [PL_MILL] = {9, 9, {0, 0, 0, 0}, {
        ".........",
        ".........",
        "k...S...k",
        "........k",
        ".........",
        ".........",
        ".Q.....y.",
        ".......x.",
        "........."}},
    [PL_LIGHT] = {9, 9, {3, 4, 3, 3}, {
        ".........",
        ".........",
        "y...S...x",
        "........y",
        ".........",
        ".........",
        ".b.....x.",
        ".......i.",
        "........."}},
    [PL_LOFT] = {9, 9, {3, 4, 3, 3}, {
        ".........",
        "......l..",
        ".........",
        ".........",
        ".........",
        ".e.....s.",
        ".......c.",
        ".h.......",
        "........."}},
    [PL_GEARS] = {9, 9, {0, 0, 0, 0}, {
        ".........",
        ".........",
        "k.......k",
        ".........",
        "k........",
        ".......G.",
        ".........",
        ".k.....y.",
        "........."}},
    [PL_UP1] = {17, 11, {5, 6, 7, 3}, {
        "...h.............",
        ".................",
        "..e..e...........",
        ".................",
        ".................",
        ".................",
        ".................",
        "..c.............e",
        "...s.............",
        ".................",
        "p..............hp"}},
    [PL_UP2] = {17, 11, {5, 6, 7, 3}, {
        ".C...............",
        ".................",
        ".....e...........",
        ".................",
        ".................",
        "..............s..",
        "..d...........a..",
        "................s",
        "..s..............",
        ".................",
        "h...i...........p"}},
    [PL_UP_SMITHY] = {21, 13, {7, 7, 7, 3}, {
        "...h.................",
        ".....................",
        "..e..e..e............",
        ".....................",
        ".....................",
        ".....................",
        ".....................",
        "..d...............c..",
        ".....................",
        "...s..............s..",
        ".....................",
        ".....................",
        "p..................hp"}},
    [PL_UP_INN] = {27, 15, {5, 7, 17, 3}, {
        "....h...h...h...h...h......",
        "...........................",
        ".S....e...e...e...e........",
        "...........................",
        "...........................",
        "...........................",
        "...........................",
        "...........................",
        "...........................",
        "...........................",
        "...........................",
        "...e....e.........e....e...",
        "...........................",
        "...........................",
        "p....h....i.....i....h....p"}},
    [PL_UP_INN2] = {27, 15, {9, 6, 9, 4}, {
        "......B...B...B...B...B....",
        "...........................",
        "...........................",
        "...........................",
        "...........................",
        "....s.................s....",
        "....d.................d....",
        "...........................",
        "....s.................s....",
        "...........................",
        "...........................",
        "...e....e.........e....e...",
        "...........................",
        "...........................",
        "p....h....i.....i....h....p"}},
};

/* ---------- which room belongs to which house ---------- */
/* In the order the houses stand in their lands' lists (rooms_find; reach.c checks it). who: whoever is at home. */
typedef struct { u8 zone, plan, flip, who[2]; const char *name; } House;
#define NOBODY 255
static const House HOUSES[] = {
    {Z_TOWN, PL_CRAFT, 0, {N_NESSA, NOBODY}, "The Weaver's House"}, {Z_TOWN, PL_FAMILY, 0, {N_NELL, NOBODY}, "Tarrant's Bakery"}, {Z_TOWN, PL_HALL, 0, {N_IDONY, NOBODY}, "The Lamplighters' House"},
    {Z_TOWN, PL_STUDY, 0, {N_PERRIN, NOBODY}, "The Schoolroom"}, {Z_TOWN, PL_FAMILY, 1, {N_SELA, NOBODY}, "The Healer's House"}, {Z_TOWN, PL_SHORE, 0, {N_GAR, NOBODY}, "The Angler's House"},
    {Z_TOWN, PL_CRAFT, 1, {N_DUNSTAN, NOBODY}, "The Cooper's House"}, {Z_TOWN, PL_SMITHY, 0, {N_SMITH, N_TOBIN}, "Bram's Smithy"}, {Z_TOWN, PL_INN, 0, {N_INN, N_FENNA}, "The Lanternrest Inn"},
    {Z_TOWN, PL_SHORE, 1, {N_BRIONY, NOBODY}, "The Garden House"}, {Z_TOWN, PL_STORE, 0, {N_PEDLAR, N_ODILE}, "Pell's Store"}, {Z_TOWN, PL_STUDY, 0, {N_TAM, N_MARGET}, "Old Tam's House"}, {Z_TOWN, PL_HALL, 1, {N_RUFUS, NOBODY}, "The Watch House"},
    {Z_FEN, PL_SHORE, 0, {N_OSRIC, NOBODY}, "The Ferryman's House"},
    {Z_DOWN, PL_FAMILY, 1, {N_TILDA, NOBODY}, "Orchard Farm"}, {Z_DOWN, PL_SHORE, 1, {N_WAT, NOBODY}, "The Shepherd's House"},
    {Z_SHORE, PL_CRAFT, 0, {N_ALDER, NOBODY}, "The Carver's House"}, {Z_SHORE, PL_FAMILY, 0, {N_THEA, NOBODY}, "Pinewatch"},
    {Z_SHORE, PL_CRAFT, 1, {N_COLM, NOBODY}, "The Net House"}, {Z_SHORE, PL_FAMILY, 1, {N_MORWEN, NOBODY}, "The Pearl Diver's House"}, {Z_SHORE, PL_HALL, 0, {N_BRAN, NOBODY}, "The Harbour House"},
    {Z_FELL, PL_SHORE, 0, {N_PETRA, NOBODY}, "The Fishers' Hut"}, {Z_FELL, PL_FAMILY, 0, {N_HOB, NOBODY}, "Hob's Kitchen"}, {Z_FELL, PL_HALL, 1, {N_EVANDER, NOBODY}, "The Riders' House"},
    {Z_FELL, PL_STORE, 1, {N_JOSS, NOBODY}, "Joss's Store"}, {Z_FELL, PL_CRAFT, 0, {N_MERCY, NOBODY}, "Mercy's House"},
    /* and after them the towers, in the order of their lands */
    {Z_TOWN, PL_BEACON, 0, {NOBODY, NOBODY}, "The Beacon"}, {Z_DOWN, PL_MILL, 0, {NOBODY, NOBODY}, "The Windmill"}, {Z_SHORE, PL_LIGHT, 0, {NOBODY, NOBODY}, "The Lighthouse"}, {Z_FELL, PL_BEACON, 0, {NOBODY, NOBODY}, "The Fell Beacon"},
};
enum { NTOWERS = 4, NDOORS = LEN(HOUSES), NHOUSES = NDOORS - NTOWERS, ROOM_LOFT = NDOORS, ROOM_UP = ROOM_LOFT + NTOWERS, ROOM_INN2 = ROOM_UP + NHOUSES, NROOMS };      /* first what has a door, then the upper floors: of the towers, of the houses, and the second one of the inn */
static House HOMES[NROOMS];
typedef struct { int zone, hx, hy, kind, x, y, w, h, up, ux, uy, down, dx, dy; } Room;       /* where its door is outside, where it lies on the map of rooms, in tiles, and the stairs: to which room (-1 none, PERCH the lamp), and where */
static Room ROOMS[NROOMS];
enum { ROOM_W = 44, ROOM_H = 36, ROOM_X = 9, ROOM_Y = 13, ROOM_COLS = 6, PERCH = 999 };
#define TOWER_R 62.0f                                   /* from the door of a tower to its middle, and as wide is it inside */

/* the room at this spot of the map of rooms, in tiles; -1 between them */
static inline int room_at(int tx, int ty) { int c = tx / ROOM_W, r = ty / ROOM_H, k = r * ROOM_COLS + c; return tx < 0 || ty < 0 || c >= ROOM_COLS || k >= NROOMS ? -1 : k; }
static int house_kind(int kind) { return kind == PR_HOUSE || kind == PR_SHOP || kind == PR_INN; }
static int tower_kind(int kind) { return kind == PR_BEACON || kind == PR_MILL || kind == PR_LIGHT; }
static inline int is_round(int k) { return k >= 0 && tower_kind(ROOMS[k].kind); }
/* ---------- up at the lamp ---------- */
/* Whoever climbs a tower to its gallery stands in the open land again, only high above it. They can go round the lamp, from
 * PERCH_IN to PERCH_OUT of its middle, and down again by the hatch behind it. */
enum { PERCH_IN = 32, PERCH_OUT = 58, PERCH_HIGH = 297 };
static int perch_mid(int zone, float x, float y, float *cx, float *cy) {      /* the tower one stands on: its room, and its middle */
    int at = -1;
    float d = 200;
    for (int k = NHOUSES; k < NDOORS; k++) if (ROOMS[k].zone == zone && ROOMS[k].kind != PR_MILL) {
        float X = ROOMS[k].hx * TILE + 8.0f, Y = ROOMS[k].hy * TILE + 13 - TOWER_R, l = hypotf(x - X, y - Y);
        if (l < d) { d = l; at = k; *cx = X; *cy = Y; }
    }
    return at;
}
static int perch_ok(int zone, float x, float y) { float cx, cy; if (perch_mid(zone, x, y, &cx, &cy) < 0) return 0; float l = hypotf(x - cx, y - cy); return l > PERCH_IN - 4 && l < PERCH_OUT + 4; }
static void perch_move(int zone, float *x, float *y, float dx, float dy) {
    float cx, cy;
    if (perch_mid(zone, *x, *y, &cx, &cy) < 0) return;
    float X = *x + dx - cx, Y = *y + dy - cy, l = hypotf(X, Y), r = clampf(l, PERCH_IN, PERCH_OUT);
    if (l < 1) { X = 0; Y = l = 1; }
    if (l < PERCH_IN) { float a = (PERCH_IN - l) / PERCH_IN * (X * dy - Y * dx > 0 ? 1 : -1), c = cosf(a), s = sinf(a), u = X * c - Y * s; Y = X * s + Y * c; X = u; }      /* straight at the lamp: round it, on the side one is on */
    *x = cx + X / l * r; *y = cy + Y / l * r;
}
static int perch_hatch(int zone, float x, float y) { float cx, cy; int k = perch_mid(zone, x, y, &cx, &cy); return k >= 0 && hypotf(x - cx, y - cy + (PERCH_IN + PERCH_OUT) / 2) < 11 ? k : -1; }

/* the letter's place in a plan */
static int plan_find(const Plan *q, char c, int *x, int *y) { for (*y = 0; *y < q->h; ++*y) for (*x = 0; *x < q->w; ++*x) if (q->row[*y][*x] == c) return 1; return 0; }
static void room_put(int k, int zone, int hx, int hy, int kind) {
    const Plan *q = &PLANS[HOMES[k].plan];
    Room *r = &ROOMS[k];
    int x, y;
    *r = (Room){zone, hx, hy, kind, k % ROOM_COLS * ROOM_W + ROOM_X, k / ROOM_COLS * ROOM_H + ROOM_Y, q->w, q->h, -1, 0, 0, -1, 0, 0};
    if (plan_find(q, 'S', &x, &y) || plan_find(q, 'l', &x, &y)) { r->ux = r->x + (HOMES[k].flip ? q->w - 1 - x : x); r->uy = r->y + y; }
}
static void room_over(int k, int below, int plan) {     /* k is the floor above that one */
    static char names[NROOMS][48];
    Room *b = &ROOMS[below], *r = &ROOMS[k];
    snprintf(names[k], sizeof names[k], "%s, %s", HOMES[k == ROOM_INN2 ? below - ROOM_UP : below].name, k == ROOM_INN2 ? "top floor" : "upstairs");
    HOMES[k] = (House){HOMES[below].zone, (u8)plan, HOMES[below].flip, {NOBODY, NOBODY}, names[k]};
    room_put(k, b->zone, b->hx, b->hy, b->kind);
    b->up = k; r->down = below; r->dx = r->x + b->ux - b->x; r->dy = r->y + b->uy - b->y;
}
/* a tower stands on a round of its own size, and nothing grows in there */
static void tower_floor(Zone *z, const Prop *p) {
    float cx = p->x, cy = p->y - TOWER_R, R = p->kind == PR_LIGHT ? 78 : p->kind == PR_BEACON ? 72 : 66;
    for (int y = (int)(cy - R) / TILE; y <= (int)(cy + R) / TILE; y++) for (int x = (int)(cx - R) / TILE; x <= (int)(cx + R) / TILE; x++) if (x >= 0 && y >= 0 && x < z->w && y < z->h && hypotf(x * TILE + 8 - cx, y * TILE + 8 - cy) < R - 2) z->block[y * z->w + x] = 1;
    if (p->kind == PR_LIGHT) for (int y = -2; y < 2; y++) for (int x = 3; x < 7; x++) z->block[((int)cy / TILE + y) * z->w + (int)cx / TILE + x] = 1;      /* the store beside it */
}
static void rooms_find(void) {
    int n = 0, t = NHOUSES;
    memcpy(HOMES, HOUSES, sizeof HOUSES);
    for (int zone = 0; zone < Z_ROOMS; zone++) {
        Zone *z = &ZN[zone];
        for (int i = 0; i < z->npr; i++) {
            const Prop *p = &z->pr[i];
            if (house_kind(p->kind) && n < NHOUSES) room_put(n++, zone, p->x / TILE, p->y / TILE, p->kind);
            if (tower_kind(p->kind) && t < NDOORS) { room_put(t++, zone, p->x / TILE, p->y / TILE, p->kind); tower_floor(z, p); }
        }
        for (int k = NHOUSES; k < t; k++) if (ROOMS[k].zone == zone) {
            int m = 0;
            for (int i = 0; i < z->npr; i++) { const Prop *p = &z->pr[i]; if (tower_kind(p->kind) || hypotf(p->x - ROOMS[k].hx * TILE - 8.0f, p->y - ROOMS[k].hy * TILE - 13 + TOWER_R) > 84) z->pr[m++] = z->pr[i]; }
            z->npr = m;
        }
    }
    for (int k = 0; k < NDOORS; k++) for (int i = -1; i <= 1; i++) for (int j = 0; j <= (k >= NHOUSES); j++) ZN[ROOMS[k].zone].block[(ROOMS[k].hy + j) * ZN[ROOMS[k].zone].w + ROOMS[k].hx + i] = 0;       /* the way in */
    for (int i = 0; i < NTOWERS; i++) { room_over(ROOM_LOFT + i, NHOUSES + i, HOMES[NHOUSES + i].plan == PL_MILL ? PL_GEARS : PL_LOFT); if (ROOMS[ROOM_LOFT + i].ux) ROOMS[ROOM_LOFT + i].up = PERCH; }
    for (int i = 0; i < NHOUSES; i++) {
        int kind = ROOMS[i].kind;
        room_over(ROOM_UP + i, i, kind == PR_INN ? PL_UP_INN : kind == PR_SHOP ? PL_UP_SMITHY : i % 2 ? PL_UP2 : PL_UP1);
        if (kind == PR_INN) room_over(ROOM_INN2, ROOM_UP + i, PL_UP_INN2);
    }
}
static void stairs_put(Zone *z, int x, int y, int v) {  /* the lowest step is the one that leads on, so it stays free */
    wprop(z, v == 2 ? PR_LADDER : v ? PR_STAIRWELL : PR_STAIRS, x, y, 0, 0); z->pr[z->npr - 1].var = 0;
    if (v != 2) for (int j = 1; j < 3; j++) for (int i = -1; i <= 1; i++) z->block[(y - j) * z->w + x + i] = 1;
}
static void make_rooms(Zone *z) {
    zalloc(z, ROOM_COLS * ROOM_W + 4, (NROOMS + ROOM_COLS - 1) / ROOM_COLS * ROOM_H + 4);
    wrect(z, 0, 0, z->w, z->h, T_ROCK);
    for (int k = 0; k < NROOMS; k++) {
        const Room *r = &ROOMS[k]; const Plan *q = &PLANS[HOMES[k].plan];
        if (is_round(k)) { for (int y = 0; y < r->h; y++) for (int x = 0; x < r->w; x++) if (hypotf(x - r->w / 2, y - r->h / 2) < 4.5f) wset(z, r->x + x, r->y + y, T_FLOOR); }
        else { wrect(z, r->x, r->y, r->w, r->h, T_FLOOR); if (r->down < 0) wrect(z, r->x + r->w / 2 - 1, r->y + r->h, 3, 2, T_FLOOR); }
        wrect(z, HOMES[k].flip ? r->x + r->w - q->rug[0] - q->rug[2] : r->x + q->rug[0], r->y + q->rug[1], q->rug[2], q->rug[3], T_RUG);
    }
    zsolid(z);
    for (int k = 0; k < NROOMS; k++) {
        const Room *r = &ROOMS[k]; const Plan *q = &PLANS[HOMES[k].plan];
        if (r->down >= 0) stairs_put(z, r->dx, r->dy, 1);
        if (r->up >= 0) stairs_put(z, r->ux, r->uy, r->up == PERCH ? 2 : 0);
        for (int y = 0; y < q->h; y++) for (int x = 0; x < q->w; x++) {
            char c = q->row[y][x];
            int X = r->x + (HOMES[k].flip ? q->w - 1 - x : x), Y = r->y + y;
            if (c == 'l') continue;
            if (c == '1' || c == '2') { int n = HOMES[k].who[c - '1']; if (n != NOBODY) { NPCS[n].x = (short)X; NPCS[n].y = (short)Y; } }
            else for (int i = 0; i < LEN(PIECE); i++) if (PIECE[i].c == c && z->npr < MAXPROPS) {
                if (HOMES[k].flip && PIECE[i].bw == 2) X++;
                wprop(z, PIECE[i].kind, X, Y, PIECE[i].bw, PIECE[i].bh);
                z->pr[z->npr - 1].var = (u8)(PIECE[i].kind == PR_BED || PIECE[i].kind == PR_PLANT ? k + x : PIECE[i].var);
            }
        }
    }
}
/* Whoever stands on this tile is in a door or on the stairs: where does that lead? In, one looks into the room; out, one stands
 * before the house. Returns 1 for a door, 2 for stairs, 3 for the ladder to the lamp. */
static int door_way(int zone, int tx, int ty, int *to, float *X, float *Y) {
    if (zone == Z_ROOMS) {
        int k = room_at(tx, ty);
        if (k < 0) return 0;
        const Room *r = &ROOMS[k];
        if (r->up == PERCH && tx == r->ux && ty == r->uy) { *to = r->zone; *X = r->hx * TILE + 8; *Y = r->hy * TILE + 13 - TOWER_R + (PERCH_IN + PERCH_OUT) / 2; return 3; }
        for (int i = 0; i < 2; i++) if ((i ? r->down : r->up) >= 0 && (i || r->up != PERCH) && ty == (i ? r->dy : r->uy) && abs(tx - (i ? r->dx : r->ux)) <= 1) {
            const Room *o = &ROOMS[i ? r->down : r->up];
            *to = Z_ROOMS; *X = (i ? o->ux : o->dx) * TILE + 8; *Y = ((i ? o->uy : o->dy) + 1) * TILE + 10;
            return 2;
        }
        if (r->down >= 0 || (is_round(k) ? ty != r->y + r->h - 1 || abs(tx - r->x - r->w / 2) > 1 : ty < r->y + r->h + 1)) return 0;
        *to = r->zone; *X = r->hx * TILE + 8; *Y = (r->hy + 2) * TILE + 8;
        find_ground(&ZN[*to], X, Y);
        return 1;
    }
    for (int k = 0; k < NDOORS; k++) if (ROOMS[k].zone == zone && ROOMS[k].hy == ty && abs(ROOMS[k].hx - tx) <= 1) {
        *to = Z_ROOMS; *X = (ROOMS[k].x + ROOMS[k].w / 2) * TILE + 8; *Y = (ROOMS[k].y + ROOMS[k].h - (is_round(k) ? 3 : 2)) * TILE + 8;
        return 1;
    }
    return 0;
}
/* the way out of the room x, y is in, in pixels: its door, or the stairs down */
static inline void room_exit(int k, float *x, float *y) { const Room *r = &ROOMS[k]; if (r->down >= 0) { *x = r->dx * TILE + 8; *y = r->dy * TILE + 8; return; } *x = (r->x + r->w / 2) * TILE + 8; *y = (r->y + r->h - is_round(k)) * TILE + 8; }
#endif
