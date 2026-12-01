// KAMRA — native gameplay tags shared by C++ systems.

#include "KamraGameplayTags.h"

namespace KamraTags
{
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(Item, "Item", "Anything the player can carry.");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(Item_Key, "Item.Key", "Keys that unlock doors.");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(Item_Key_Room312, "Item.Key.Room312", "Brass key for Room 312.");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(Item_Evidence, "Item.Evidence", "Story evidence; can be secured.");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(Item_Evidence_Photograph1974, "Item.Evidence.Photograph1974", "Lobby photograph dated 1974.");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(Item_Tool, "Item.Tool", "Usable tools.");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(Item_Tool_Noisemaker, "Item.Tool.Noisemaker", "Distraction tool.");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(Item_Tool_Bottle, "Item.Tool.Noisemaker.Bottle", "Glass bottle: throw it to make a noise elsewhere.");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(Item_Toy, "Item.Toy", "Room 312 nursery toys.");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(Item_Toy_SpinningTop, "Item.Toy.SpinningTop", "Wooden spinning top.");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(Item_Toy_Block, "Item.Toy.Block", "Painted toy block.");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(Item_Toy_MusicBox, "Item.Toy.MusicBox", "Wind-up music box.");
}
