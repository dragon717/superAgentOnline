#pragma once
// Shared between the game, both present hooks and Metal. ID zero is empty.
// 128..131 are physical handles, 132..147 residents, 148..167 environment.
// 168..178 AF sculpting, 179..204 rendering lessons, 205..206 desktop face recipe.
// 207..208 are the independent map and GM grab bars.
// 209..227 map directory, 14 safe destinations and rescue.
// 228 is the map sidebar, 229 opens the NPC list, 230..240 locate live markers.
#define SAO_CONTROL_CAPACITY 241
