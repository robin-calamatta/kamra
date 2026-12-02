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
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(Item_Key_Expedition, "Item.Key.Expedition", "Key for the locked door inside an expedition.");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(Item_Relic, "Item.Relic", "Something taken from a guest room nightmare, to be given back at its altar.");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(Item_Evidence_LedgerPage, "Item.Evidence.LedgerPage", "Torn page from the 1974 guest ledger.");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(Item_Evidence_Cassette, "Item.Evidence.Cassette", "Unlabelled cassette tape.");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(Item_Evidence_StaffBadge, "Item.Evidence.StaffBadge", "Blank staff name badge.");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(Item_Evidence_Polaroid, "Item.Evidence.Polaroid", "Polaroid of an empty corridor.");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(Item_Evidence_RoomServiceTicket, "Item.Evidence.RoomServiceTicket", "Room service ticket for Room 312.");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(Item_Evidence_ChildDrawing, "Item.Evidence.ChildDrawing", "A child's drawing of the hotel.");
}
