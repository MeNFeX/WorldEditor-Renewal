#include "StdAfx.h"
#ifdef ENABLE_IKASHOP_RENEWAL
#include "PythonNetworkStream.h"
#include "Packet.h"
#include "PythonIkarusShop.h"

namespace
{
template <typename TCount, typename TMax>
bool ValidateOfflineshopRecvCount(TCount count, TMax maxCount, const char* name)
{
	if (static_cast<unsigned>(count) > static_cast<unsigned>(maxCount))
	{
		TraceError("Offlineshop recv: invalid %s count %u (max %u)", name, static_cast<unsigned>(count), static_cast<unsigned>(maxCount));
		return false;
	}
	return true;
}
}

bool CPythonNetworkStream::RecvOfflineshopPacket()
{
	TPacketGCNewOfflineshop pack;
	if(!Recv(sizeof(pack), &pack))
		return false;

	switch (pack.subheader)
	{
		case ikashop::SUBHEADER_GC_SHOP_OPEN:
			return RecvOfflineshopShopOpen();

		case ikashop::SUBHEADER_GC_SHOP_OPEN_OWNER:
			return RecvOfflineshopShopOpenOwner();

		case ikashop::SUBHEADER_GC_SHOP_OPEN_OWNER_NO_SHOP:
			return RecvOfflineshopShopOpenOwnerNoShop();

		case ikashop::SUBHEADER_GC_SHOP_EXPIRED_GUESTING:
			return RecvOfflineshopShopExpiredGuesting();

		case ikashop::SUBHEADER_GC_SHOP_REMOVE_ITEM_OWNER:
			return RecvOfflineshopShopRemoveItem(true);

		case ikashop::SUBHEADER_GC_SHOP_REMOVE_ITEM_GUEST:
			return RecvOfflineshopShopRemoveItem(false);

		case ikashop::SUBHEADER_GC_SHOP_EDIT_ITEM_GUEST:
			return RecvOfflineshopShopGuestEditItem();

		case ikashop::SUBHEADER_GC_SHOP_EDIT_ITEM_OWNER:
			return RecvOfflineshopShopOwnerEditItem();

		case ikashop::SUBHEADER_GC_SHOP_FILTER_RESULT:
			return RecvOfflineshopShopFilterResult();

		case ikashop::SUBHEADER_GC_OFFER_LIST:
			return RecvOfflineshopOfferList();

		case ikashop::SUBHEADER_GC_SHOP_SAFEBOX_REFRESH:
			return RecvOfflineshopShopSafeboxRefresh();
#ifdef USE_IKASHOP_UI_RENEWED
		case ikashop::SUBHEADER_GC_SHOP_SAFEBOX_REFRESH_VALUTES:
			return RecvOfflineshopShopSafeboxRefreshValutes();
#endif
		case ikashop::SUBHEADER_GC_SHOP_SAFEBOX_REMOVE_ITEM:
			return RecvOfflineshopShopSafeboxRemoveItem();

		case ikashop::SUBHEADER_GC_SHOP_SAFEBOX_ADD_ITEM:
			return RecvOfflineshopShopSafeboxAddItem();

		case ikashop::SUBHEADER_GC_AUCTION_LIST:
			return RecvOfflineshopAuctionList();

		case ikashop::SUBHEADER_GC_OPEN_MY_AUCTION:
			return RecvOfflineshopOpenMyAuction();

		case ikashop::SUBHEADER_GC_OPEN_MY_AUCTION_NO_AUCTION:
			return RecvOfflineshopOpenMyAuctionNoAuction();

		case ikashop::SUBHEADER_GC_OPEN_AUCTION:
			return RecvOfflineshopOpenAuction();

		case ikashop::SUBHEDAER_GC_POPUP_MESSAGE:
			return RecvOfflineshopPopupMessage();

#ifdef ENABLE_IKASHOP_ENTITIES
		case ikashop::SUBHEADER_GC_INSERT_SHOP_ENTITY:
			return RecvOfflineshopInsertEntity();

		case ikashop::SUBHEADER_GC_REMOVE_SHOP_ENTITY:
			return RecvOfflineshopRemoveEntity();
#endif

		case ikashop::SUBHEADER_GC_BOARD_COUNTERS:
			return RecvOfflineshopBoardCounters();

#ifdef EXTEND_IKASHOP_PRO
		case ikashop::SUBHEADER_GC_NOTIFICATION_LIST:
			return RecvOfflineshopNotificationList();

		case ikashop::SUBHEADER_GC_NOTIFICATION_PUSH:
			return RecvOfflineshopNotificationPush();
#endif
#ifdef EXTEND_IKASHOP_ULTIMATE
		case ikashop::SUBHEADER_GC_PRICE_AVERAGE_RESPONSE:
			return RecvOfflineshopPriceAverageResponse();
#endif

		case ikashop::SUBHEADER_GC_SEARCH_RESULT_DELETE:
			return RecvOfflineshopSearchResultDelete();
#ifdef USE_OFFLINESHOP_SEARCH_V2
        case ikashop::SUBHEADER_GC_SHOP_SEARCH_RESULT:
        {
            return RecvShopSearchResult();
        }
#endif
		default:
			TraceError("UNKNOWN OFFLINESHOP SUBHEADER : %d ",pack.subheader);
			return false;
	}
}

bool CPythonNetworkStream::RecvOfflineshopShopOpen()
{
	ikashop::TSubPacketGCShopOpen subpack;
	if(!Recv(sizeof(subpack) , &subpack))
		return false;

#ifdef EXTEND_IKASHOP_ULTIMATE
	std::vector<ikashop::TShopItemView> items;
#else
	std::vector<ikashop::TShopItem> items;
#endif

	if(!ValidateOfflineshopRecvCount(subpack.shop.count, static_cast<DWORD>(ikashop::OFFLINESHOP_MAX_ITEMS_PER_SHOP), "shop item"))
		return false;

	items.resize(subpack.shop.count);
	if(subpack.shop.count > 0)
		if(!Recv(sizeof(items[0])*items.size(), items.data()))
			return false;

#ifdef _DEBUG
	if (!items.empty())
		Tracef("IKASHOP DEBUG SHOP_OPEN: item[0] vnum=%u price.yang=%lld sizeof(TShopItem)=%u\n",
			items[0].vnum, items[0].price.yang, static_cast<unsigned>(sizeof(items[0])));
#endif

	CPythonIkarusShop::Instance().OpenShop(subpack.shop, items);
	return true;
}

bool CPythonNetworkStream::RecvOfflineshopShopOpenOwner()
{
	ikashop::TSubPacketGCShopOpenOwner subpack;
	if (!Recv(sizeof(subpack) , &subpack))
		return false;

#ifdef EXTEND_IKASHOP_ULTIMATE
	std::vector<ikashop::TShopItemView> items;
#else
	std::vector<ikashop::TShopItem> items;
#endif
	if(!ValidateOfflineshopRecvCount(subpack.shop.count, static_cast<DWORD>(ikashop::OFFLINESHOP_MAX_ITEMS_PER_SHOP), "shop item"))
		return false;

	items.resize(subpack.shop.count);
	
	if(subpack.shop.count!=0)
		if(!Recv(sizeof(items[0]) * subpack.shop.count, items.data()))
			return false;

#ifdef _DEBUG
	if (!items.empty())
		Tracef("IKASHOP DEBUG SHOP_OPEN_OWNER: item[0] vnum=%u price.yang=%lld sizeof(TShopItem)=%u\n",
			items[0].vnum, items[0].price.yang, static_cast<unsigned>(sizeof(items[0])));
#endif

#ifdef USE_IKASHOP_UI_RENEWED
	CPythonIkarusShop::Instance().OpenShopOwner(subpack.shop, items, subpack.valute);
#else
	CPythonIkarusShop::Instance().OpenShopOwner(subpack.shop, items);
#endif
	return true;
}

bool CPythonNetworkStream::RecvOfflineshopShopOpenOwnerNoShop()
{
#ifdef USE_IKASHOP_UI_RENEWED
	ikashop::TValutesInfo subpack;
	if (!Recv(sizeof(subpack), &subpack))
	{
		return false;
	}
#endif

#ifdef USE_IKASHOP_UI_RENEWED
	CPythonIkarusShop::instance().OpenShopOwnerNoShop(subpack);
#else
	CPythonIkarusShop::instance().OpenShopOwnerNoShop();
#endif
	return true;
}

bool CPythonNetworkStream::RecvOfflineshopShopExpiredGuesting()
{
	ikashop::TSubPacketGCShopExpiredGuesting subpack;
	if(!Recv(sizeof(subpack), &subpack))
		return false;

	CPythonIkarusShop::instance().ShopExpiredGuesting(subpack.ownerid);
	return true;
}

bool CPythonNetworkStream::RecvOfflineshopShopRemoveItem(bool owner)
{
	ikashop::TSubPacketGCShopRemoveItem subpack;
	if(!Recv(sizeof(subpack), &subpack))
		return false;

	CPythonIkarusShop::instance().ShopRemoveItem(owner, subpack.itemid);
	return true;
}

bool CPythonNetworkStream::RecvOfflineshopShopGuestEditItem()
{
	ikashop::TSubPacketGCShopEditItem subpack;
	if (!Recv(sizeof(subpack), &subpack))
		return false;

	CPythonIkarusShop::instance().ShopGuestEditItem(subpack.itemid, subpack.price);
	return true;
}

bool CPythonNetworkStream::RecvOfflineshopShopOwnerEditItem()
{
	ikashop::TSubPacketGCShopEditItem subpack;
	if (!Recv(sizeof(subpack), &subpack))
		return false;

	CPythonIkarusShop::instance().ShopOwnerEditItem(subpack.itemid, subpack.price);
	return true;
}

bool CPythonNetworkStream::RecvOfflineshopShopFilterResult()
{
	ikashop::TSubPacketGCShopFilterResult subpack;
	if(!Recv(sizeof(subpack) , &subpack))
		return false;

	if(!ValidateOfflineshopRecvCount(subpack.count, static_cast<DWORD>(ikashop::OFFLINESHOP_MAX_SEARCH_RESULT), "filter result"))
		return false;

	std::vector<ikashop::TSearchResultInfo> items(static_cast<size_t>(subpack.count));
	if(subpack.count != 0)
		if(!Recv(items.size() * sizeof(items[0]), items.data()))
			return false;

	CPythonIkarusShop::Instance().ShopFilterResult(items);
	return true;
}

bool CPythonNetworkStream::RecvOfflineshopOfferList() //offlineshop-updated 03/08/19
{
	ikashop::TSubPacketGCShopOfferList subpack;
	if(!Recv(sizeof(subpack) , &subpack))
		return false;

	if(!ValidateOfflineshopRecvCount(subpack.offercount, static_cast<DWORD>(ikashop::OFFLINESHOP_MAX_OFFER_LIST), "offer list"))
		return false;

	
	std::vector<ikashop::TOfferListElement> vec;
	vec.resize(subpack.offercount);

	if (subpack.offercount != 0)
		if (!Recv(sizeof(ikashop::TOfferListElement)*subpack.offercount, &vec[0]))
			return false;

	CPythonIkarusShop::instance().OfferListReceived(vec);
	return true;
}

bool CPythonNetworkStream::RecvOfflineshopShopSafeboxRefresh()
{
	ikashop::TSubPacketGCShopSafeboxRefresh subpack;
	if(!Recv(sizeof(subpack), &subpack))
		return false;

	if(!ValidateOfflineshopRecvCount(subpack.itemcount, static_cast<DWORD>(ikashop::OFFLINESHOP_MAX_SAFEBOX_SIZE), "safebox item"))
		return false;

	std::vector<ikashop::TShopPlayerItem> items;
	items.resize(subpack.itemcount);

	if(subpack.itemcount != 0)
		if (!Recv(sizeof(ikashop::TShopPlayerItem) * items.size(), &items[0]))
			return false;

	CPythonIkarusShop::instance().SafeboxRefresh(subpack.valute, items);
	return true;
}

#ifdef USE_IKASHOP_UI_RENEWED
bool CPythonNetworkStream::RecvOfflineshopShopSafeboxRefreshValutes()
{
	ikashop::TSubPacketGCShopSafeboxRefreshValutes subpack;
	if (!Recv(sizeof(subpack), &subpack))
	{
		return false;
	}

	CPythonIkarusShop::instance().SafeboxRefreshValutes(subpack.valute);
	return true;
}
#endif

bool CPythonNetworkStream::RecvOfflineshopShopSafeboxRemoveItem()
{
	ikashop::TSubPacketGCShopSafeboxRemoveItem subpack{};
	if(!Recv(sizeof(subpack), &subpack))
		return false;

	CPythonIkarusShop::instance().SafeboxRemoveItem(subpack.itemid);
	return true;
}

bool CPythonNetworkStream::RecvOfflineshopShopSafeboxAddItem()
{
	ikashop::TSubPacketGCShoppingSafeboxAddItem subpack{};
	if (!Recv(sizeof(subpack), &subpack))
		return false;

	CPythonIkarusShop::instance().SafeboxAddItem(subpack.item);
	return true;
}

bool CPythonNetworkStream::RecvOfflineshopAuctionList()
{
	ikashop::TSubPacketGCAuctionList subpack;
	if(!Recv(sizeof(subpack) , &subpack))
		return false;

	if(!ValidateOfflineshopRecvCount(subpack.count, static_cast<DWORD>(ikashop::OFFLINESHOP_MAX_AUCTION_LIST), "auction list"))
		return false;

	std::vector<ikashop::TAuctionListElement> vector;
	vector.resize(subpack.count);

	if(subpack.count!=0)
		if(!Recv(sizeof(vector[0]) * vector.size(), &vector[0]))
			return false;

	CPythonIkarusShop::instance().AuctionList(vector);
	return true;
}

bool CPythonNetworkStream::RecvOfflineshopOpenMyAuction()
{
	ikashop::TSubPacketGCAuctionOpen subpack;
	if(!Recv(sizeof(subpack) , &subpack))
		return false;

	if(!ValidateOfflineshopRecvCount(subpack.offercount, static_cast<DWORD>(ikashop::OFFLINESHOP_MAX_AUCTION_LIST), "auction offer"))
		return false;

	std::vector<ikashop::TAuctionOfferInfo> offers;
	offers.resize(subpack.offercount);

	if(subpack.offercount!= 0)
		if(!Recv(sizeof(offers[0]) * offers.size() , &offers[0]))
			return false;
#ifdef EXTEND_IKASHOP_ULTIMATE
	CPythonIkarusShop::instance().MyAuctionOpen(subpack.auction, offers, subpack.priceavg);
#else
	CPythonIkarusShop::instance().MyAuctionOpen(subpack.auction, offers);
#endif
	return true;
}

bool CPythonNetworkStream::RecvOfflineshopOpenMyAuctionNoAuction()
{
	CPythonIkarusShop::instance().OpenMyAuctionNoAuction();
	return true;
}

bool CPythonNetworkStream::RecvOfflineshopOpenAuction()
{
	ikashop::TSubPacketGCAuctionOpen subpack;
	if(!Recv(sizeof(subpack) , &subpack))
		return false;

	if(!ValidateOfflineshopRecvCount(subpack.offercount, static_cast<DWORD>(ikashop::OFFLINESHOP_MAX_AUCTION_LIST), "auction offer"))
		return false;

	std::vector<ikashop::TAuctionOfferInfo> offers;
	offers.resize(subpack.offercount);

	if(subpack.offercount!= 0)
		if(!Recv(sizeof(offers[0]) * offers.size() , &offers[0]))
			return false;

#ifdef EXTEND_IKASHOP_ULTIMATE
	CPythonIkarusShop::instance().AuctionOpen(subpack.auction, offers, subpack.priceavg);
#else
	CPythonIkarusShop::instance().AuctionOpen(subpack.auction, offers);
#endif
	return true;
}

bool CPythonNetworkStream::RecvOfflineshopPopupMessage()
{
	// receiving string
	ikashop::TSubPacketGCPopupMessage pack;
	if (!Recv(sizeof(pack), &pack))
		return false;

	// safely terminating string
	pack.localeString[pack.MESSAGE_LEN-1] = 0;

	CPythonIkarusShop::instance().PopupMessage(pack.localeString);
	return true;
}

bool CPythonNetworkStream::RecvOfflineshopSearchResultDelete()
{
	// getting itemid
	DWORD itemid = 0;
	if (!Recv(sizeof(itemid), &itemid))
		return false;

	CPythonIkarusShop::instance().DeleteSearchResult(itemid);
	return true;
}

bool CPythonNetworkStream::RecvOfflineshopBoardCounters()
{
	ikashop::TSubPacketGCBoardCounters subpack;
	if (!Recv(sizeof(subpack), &subpack))
		return false;

#ifdef EXTEND_IKASHOP_PRO
	CPythonIkarusShop::Instance().RefreshBoardCounters(subpack.safebox, subpack.auction, subpack.offers, subpack.notification);
#else
	CPythonIkarusShop::Instance().RefreshBoardCounters(subpack.safebox, subpack.auction, subpack.offers);
#endif
	return true;
}

#ifdef EXTEND_IKASHOP_PRO
bool CPythonNetworkStream::RecvOfflineshopNotificationPush()
{
	ikashop::TNotificationInfo notification{};
	if (!Recv(sizeof(notification), &notification))
		return false;

	CPythonIkarusShop::Instance().PushNotification(notification);

#ifdef EXTEND_IKASHOP_PRO
	if (notification.type == ikashop::ENotificationType::SELLER_SOLD_ITEM && notification.what != 0)
	{
		PyCallClassMemberFunc(
			m_apoPhaseWnd[PHASE_WINDOW_GAME],
			"BINARY_IKashopSoldToast",
			Py_BuildValue("(is)", notification.what, notification.format));
	}
#endif

	return true;
}

bool CPythonNetworkStream::RecvOfflineshopNotificationList()
{
	ikashop::TSubPacketGCNotificationList subpack;
	if (!Recv(sizeof(subpack), &subpack))
		return false;

	if(!ValidateOfflineshopRecvCount(subpack.count, static_cast<DWORD>(ikashop::OFFLINESHOP_MAX_NOTIFICATIONS), "notification"))
		return false;

	std::vector<ikashop::TNotificationInfo> notifications;
	notifications.resize(subpack.count);

	if(subpack.count != 0)
		if(!Recv(notifications.size() * sizeof(ikashop::TNotificationInfo), notifications.data()))
			return false;

	CPythonIkarusShop::Instance().SetNotificationList(notifications);
	return true;
}
#endif

#ifdef EXTEND_IKASHOP_ULTIMATE
bool CPythonNetworkStream::RecvOfflineshopPriceAverageResponse()
{
	long long average = 0;
	if(!Recv(sizeof(average), &average))
		return false;

	CPythonIkarusShop::instance().PriceAverageResponse(average);
	return true;
}
#endif

#ifdef ENABLE_IKASHOP_ENTITIES
bool CPythonNetworkStream::RecvOfflineshopInsertEntity()
{
	ikashop::TSubPacketGCInsertShopEntity subpack;
	if(!Recv(sizeof(subpack) , &subpack))
		return false;

	CPythonIkarusShop::Instance().InsertEntity(subpack.vid, subpack.type, subpack.name, subpack.x, subpack.y, subpack.z);
	return true;
}

bool CPythonNetworkStream::RecvOfflineshopRemoveEntity()
{
	ikashop::TSubPacketGCRemoveShopEntity subpack;
	if(!Recv(sizeof(subpack) , &subpack))
		return false;

	CPythonIkarusShop::Instance().RemoveEntity(subpack.vid);
	return true;
}

void CPythonNetworkStream::SendIkarusShopOnClickShopEntity(DWORD dwPickedShopVID)
{
	TPacketCGNewOfflineShop pack;
	pack.header = HEADER_CG_NEW_OFFLINESHOP;
	pack.subheader = ikashop::SUBHEADER_CG_CLICK_ENTITY;
	pack.size = sizeof(pack) + sizeof(ikashop::TSubPacketCGShopClickEntity);

	ikashop::TSubPacketCGShopClickEntity subpack;
	subpack.vid = dwPickedShopVID;

	if (!Send(sizeof(pack), &pack))
	{
		TraceError("CANNOT SEND OFFLINESHOP PACKET : SUBHEADER %d - pack",pack.subheader);
		return;
	}

	if(!Send(sizeof(subpack), &subpack))
		TraceError("CANNOT SEND OFFLINESHOP PACKET : SUBHEADER %d - subpack ", pack.subheader);
}

#if defined(ENABLE_IKASHOP_ENTITIES) && !defined(USE_IKASHOP_UI_RENEWED)
void CPythonNetworkStream::SendIkarusShopMoveShopEntity()
{
	TPacketCGNewOfflineShop pack;
	pack.header = HEADER_CG_NEW_OFFLINESHOP;
	pack.subheader = ikashop::SUBHEADER_CG_MOVE_SHOP_ENTITY;
	pack.size = sizeof(pack);

	if (!Send(sizeof(pack), &pack))
	{
		TraceError("CANNOT SEND OFFLINESHOP PACKET : SUBHEADER %d - pack", pack.subheader);
		return;
	}
}
#endif

#ifdef USE_IKASHOP_UI_RENEWED
void CPythonNetworkStream::SendTeleportToShopEntity(DWORD dwPID)
{
	TPacketCGNewOfflineShop pack;
	pack.header = HEADER_CG_NEW_OFFLINESHOP;
	pack.subheader = ikashop::SUBHEADER_CG_TELEPORT_TO_SHOP_ENTITY;
	pack.size = sizeof(pack) + sizeof(ikashop::TSubPacketCGShopClickEntity);

	ikashop::TSubPacketCGShopClickEntity subpack;
	subpack.vid = dwPID;

	if (!Send(sizeof(pack), &pack))
	{
		TraceError("CANNOT SEND OFFLINESHOP PACKET : SUBHEADER %u - pack", pack.subheader);
		return;
	}

	if (!Send(sizeof(subpack), &subpack))
	{
		TraceError("CANNOT SEND OFFLINESHOP PACKET : SUBHEADER %u - subpack ", pack.subheader);
	}
}
#endif
#endif

void CPythonNetworkStream::SendIkarusShopCreateShop()
{
	TPacketCGNewOfflineShop pack{};
	pack.header = HEADER_CG_NEW_OFFLINESHOP;
	pack.subheader	= ikashop::SUBHEADER_CG_SHOP_CREATE_NEW;
	pack.size = sizeof(pack);

	if (!Send(sizeof(pack), &pack))
		TraceError("CANNOT SEND OFFLINESHOP PACKET : SUBHEADER %d - pack", pack.subheader);
}

void CPythonNetworkStream::SendIkarusShopCreateShopEx(const char* name, int shopVnum, int shopTitle)
{
	TPacketCGNewOfflineShop pack{};
	pack.header = HEADER_CG_NEW_OFFLINESHOP;
	pack.subheader = ikashop::SUBHEADER_CG_SHOP_CREATE_NEW;
	pack.size = sizeof(pack) + sizeof(ikashop::TSubPacketCGShopCreateNew);

	ikashop::TSubPacketCGShopCreateNew subpack{};
	if (name && name[0])
		strncpy(subpack.name, name, sizeof(subpack.name) - 1);
	subpack.shopVnum = shopVnum;
	subpack.shopTitle = shopTitle;

	if (!Send(sizeof(pack), &pack))
	{
		TraceError("CANNOT SEND OFFLINESHOP PACKET : SUBHEADER %d - pack", pack.subheader);
		return;
	}
	if (!Send(sizeof(subpack), &subpack))
		TraceError("CANNOT SEND OFFLINESHOP PACKET : SUBHEADER %d - subpack", pack.subheader);
}

void CPythonNetworkStream::SendIkarusShopForceCloseShop()
{
	TPacketCGNewOfflineShop pack;
	pack.header	= HEADER_CG_NEW_OFFLINESHOP;
	pack.subheader	= ikashop::SUBHEADER_CG_SHOP_FORCE_CLOSE;
	pack.size		= sizeof(pack);

	if (!Send(sizeof(pack), &pack))
	{
		TraceError("CANNOT SEND OFFLINESHOP PACKET : SUBHEADER %d - pack",pack.subheader);
		return;
	}
}

void CPythonNetworkStream::SendIkarusShopRequestShopList()
{
	TPacketCGNewOfflineShop pack;
	pack.header	= HEADER_CG_NEW_OFFLINESHOP;
	pack.subheader	= ikashop::SUBHEADER_CG_SHOP_REQUEST_SHOPLIST;
	pack.size		= sizeof(pack);

	if (!Send(sizeof(pack), &pack))
	{
		TraceError("CANNOT SEND OFFLINESHOP PACKET : SUBHEADER %d - pack",pack.subheader);
		return;
	}
}

void CPythonNetworkStream::SendIkarusShopOpenShop(DWORD dwOwnerID)
{
	TPacketCGNewOfflineShop pack;
	pack.header	= HEADER_CG_NEW_OFFLINESHOP;
	pack.subheader	= ikashop::SUBHEADER_CG_SHOP_OPEN;
	pack.size		= sizeof(pack) + sizeof(ikashop::TSubPacketCGShopOpen);

	ikashop::TSubPacketCGShopOpen subpack;
	subpack.ownerid = dwOwnerID;

	if (!Send(sizeof(pack), &pack))
	{
		TraceError("CANNOT SEND OFFLINESHOP PACKET : SUBHEADER %d - pack",pack.subheader);
		return;
	}

	if(!Send(sizeof(subpack), &subpack))
	{
		TraceError("CANNOT SEND OFFLINESHOP PACKET : SUBHEADER %d - subpack ",pack.subheader);
		return;
	}
}

void CPythonNetworkStream::SendIkarusShopOpenShopOwner()
{
	TPacketCGNewOfflineShop pack;
	pack.header	= HEADER_CG_NEW_OFFLINESHOP;
	pack.subheader	= ikashop::SUBHEADER_CG_SHOP_OPEN_OWNER;
	pack.size		= sizeof(pack);

	if (!Send(sizeof(pack), &pack))
	{
		TraceError("CANNOT SEND OFFLINESHOP PACKET : SUBHEADER %d - pack",pack.subheader);
		return;
	}
}


void CPythonNetworkStream::SendIkarusShopBuyItem(DWORD dwOwnerID, DWORD dwItemID, bool isSearch, long long TotalPriceSeen) //patch seen price check
{
	TPacketCGNewOfflineShop pack;
	pack.header = HEADER_CG_NEW_OFFLINESHOP;
	pack.subheader = ikashop::SUBHEADER_CG_SHOP_BUY_ITEM;
	pack.size = sizeof(pack) + sizeof(ikashop::TSubPacketCGShopBuyItem);

	ikashop::TSubPacketCGShopBuyItem subpack;
	subpack.itemid = dwItemID;
	subpack.ownerid = dwOwnerID;
	subpack.searching = isSearch;

	//patch seen price check
	subpack.seenprice = TotalPriceSeen;

	if (!Send(sizeof(pack), &pack))
	{
		TraceError("CANNOT SEND OFFLINESHOP PACKET : SUBHEADER %d - pack", pack.subheader);
		return;
	}

	if (!Send(sizeof(subpack), &subpack))
	{
		TraceError("CANNOT SEND OFFLINESHOP PACKET : SUBHEADER %d - subpack ", pack.subheader);
		return;
	}
}

void CPythonNetworkStream::SendIkarusShopAddItem(ikashop::TShopItemInfo& itemInfo)
{
	TPacketCGNewOfflineShop pack;
	pack.header	= HEADER_CG_NEW_OFFLINESHOP;
	pack.subheader = ikashop::SUBHEADER_CG_SHOP_ADD_ITEM;
	pack.size = sizeof(pack) + sizeof(ikashop::TSubPacketCGAddItem);

	ikashop::TSubPacketCGAddItem subpack;
	subpack.pos = itemInfo.pos;
	subpack.price = itemInfo.price;
	subpack.destpos = itemInfo.destpos;

	if (!Send(sizeof(pack), &pack))
	{
		TraceError("CANNOT SEND OFFLINESHOP PACKET : SUBHEADER %d - pack",pack.subheader);
		return;
	}

	if(!Send(sizeof(subpack), &subpack))
	{
		TraceError("CANNOT SEND OFFLINESHOP PACKET : SUBHEADER %d - subpack ",pack.subheader);
		return;
	}
}

void CPythonNetworkStream::SendIkarusShopRemoveItem(DWORD dwItemID)
{
	TPacketCGNewOfflineShop pack;
	pack.header	= HEADER_CG_NEW_OFFLINESHOP;
	pack.subheader	= ikashop::SUBHEADER_CG_SHOP_REMOVE_ITEM;
	pack.size		= sizeof(pack) + sizeof(ikashop::TSubPacketCGRemoveItem);

	ikashop::TSubPacketCGRemoveItem subpack;
	subpack.itemid	= dwItemID;

	if (!Send(sizeof(pack), &pack))
	{
		TraceError("CANNOT SEND OFFLINESHOP PACKET : SUBHEADER %d - pack",pack.subheader);
		return;
	}

	if(!Send(sizeof(subpack), &subpack))
	{
		TraceError("CANNOT SEND OFFLINESHOP PACKET : SUBHEADER %d - subpack ",pack.subheader);
		return;
	}
}

void CPythonNetworkStream::SendOfflineShopEditItem(DWORD dwItemID, const ikashop::TPriceInfo& price)
{
	TPacketCGNewOfflineShop pack;
	pack.header = HEADER_CG_NEW_OFFLINESHOP;
	pack.subheader	= ikashop::SUBHEADER_CG_SHOP_EDIT_ITEM;
	pack.size = sizeof(pack) + sizeof(ikashop::TSubPacketCGEditItem);

	ikashop::TSubPacketCGEditItem subpack;
	subpack.itemid = dwItemID;
	subpack.price = price;

	if (!Send(sizeof(pack), &pack))
	{
		TraceError("CANNOT SEND OFFLINESHOP PACKET : SUBHEADER %d - pack",pack.subheader);
		return;
	}

	if(!Send(sizeof(subpack), &subpack))
	{
		TraceError("CANNOT SEND OFFLINESHOP PACKET : SUBHEADER %d - subpack ",pack.subheader);
		return;
	}
}

void CPythonNetworkStream::SendIkarusShopFilterRequest(const ikashop::TFilterInfo& filter)
{
	TPacketCGNewOfflineShop pack;
	pack.header	= HEADER_CG_NEW_OFFLINESHOP;
	pack.subheader	= ikashop::SUBHEADER_CG_SHOP_FILTER_REQUEST;
	pack.size		= sizeof(pack) + sizeof(ikashop::TSubPacketCGFilterRequest);

	ikashop::TSubPacketCGFilterRequest subpack;
	subpack.filter = filter;

	if (!Send(sizeof(pack), &pack))
	{
		TraceError("CANNOT SEND OFFLINESHOP PACKET : SUBHEADER %d - pack",pack.subheader);
		return;
	}

	if(!Send(sizeof(subpack), &subpack))
	{
		TraceError("CANNOT SEND OFFLINESHOP PACKET : SUBHEADER %d - subpack ",pack.subheader);
		return;
	}
}

void CPythonNetworkStream::SendIkarusShopSearchFillRequest()
{
	TPacketCGNewOfflineShop pack;
	pack.header = HEADER_CG_NEW_OFFLINESHOP;
	pack.subheader = ikashop::SUBHEADER_CG_SHOP_SEARCH_FILL_REQUEST;
	pack.size = sizeof(pack);

	if (!Send(sizeof(pack), &pack))
	{
		TraceError("CANNOT SEND OFFLINESHOP PACKET : SUBHEADER %d - pack", pack.subheader);
		return;
	}
}

void CPythonNetworkStream::SendIkarusShopOfferCreate(const ikashop::TOfferInfo& offer)
{
	TPacketCGNewOfflineShop pack;
	pack.header	= HEADER_CG_NEW_OFFLINESHOP;
	pack.subheader	= ikashop::SUBHEADER_CG_SHOP_OFFER_CREATE;
	pack.size		= sizeof(pack) + sizeof(ikashop::TSubPacketCGOfferCreate);

	ikashop::TSubPacketCGOfferCreate subpack;
	subpack.offer = offer;

	if (!Send(sizeof(pack), &pack))
	{
		TraceError("CANNOT SEND OFFLINESHOP PACKET : SUBHEADER %d - pack",pack.subheader);
		return;
	}

	if(!Send(sizeof(subpack), &subpack))
	{
		TraceError("CANNOT SEND OFFLINESHOP PACKET : SUBHEADER %d - subpack ",pack.subheader);
		return;
	}
}

void CPythonNetworkStream::SendIkarusShopOfferAccept(DWORD dwOfferID)
{
	TPacketCGNewOfflineShop pack;
	pack.header	= HEADER_CG_NEW_OFFLINESHOP;
	pack.subheader	= ikashop::SUBHEADER_CG_SHOP_OFFER_ACCEPT;
	pack.size		= sizeof(pack) + sizeof(ikashop::TSubPacketCGOfferAccept);

	ikashop::TSubPacketCGOfferAccept subpack;
	subpack.offerid	= dwOfferID;

	if (!Send(sizeof(pack), &pack))
	{
		TraceError("CANNOT SEND OFFLINESHOP PACKET : SUBHEADER %d - pack",pack.subheader);
		return;
	}

	if(!Send(sizeof(subpack), &subpack))
	{
		TraceError("CANNOT SEND OFFLINESHOP PACKET : SUBHEADER %d - subpack ",pack.subheader);
		return;
	}
}

void CPythonNetworkStream::SendIkarusShopOfferCancel(DWORD dwOfferID, DWORD dwOwnerID)
{
	TPacketCGNewOfflineShop pack;
	pack.header	= HEADER_CG_NEW_OFFLINESHOP;
	pack.subheader	= ikashop::SUBHEADER_CG_SHOP_OFFER_CANCEL;
	pack.size		= sizeof(pack) + sizeof(ikashop::TSubPacketCGOfferCancel);

	ikashop::TSubPacketCGOfferCancel subpack;
	subpack.offerid	= dwOfferID;
	subpack.ownerid	= dwOwnerID;

	if (!Send(sizeof(pack), &pack))
	{
		TraceError("CANNOT SEND OFFLINESHOP PACKET : SUBHEADER %d - pack",pack.subheader);
		return;
	}

	if(!Send(sizeof(subpack), &subpack))
	{
		TraceError("CANNOT SEND OFFLINESHOP PACKET : SUBHEADER %d - subpack ",pack.subheader);
		return;
	}
}

void CPythonNetworkStream::SendIkarusShopOfferListRequest()
{
	TPacketCGNewOfflineShop pack;
	pack.header	= HEADER_CG_NEW_OFFLINESHOP;
	pack.subheader = ikashop::SUBHEADER_CG_SHOP_REQUEST_OFFER_LIST;
	pack.size = sizeof(pack);

	if (!Send(sizeof(pack), &pack))
	{
		TraceError("CANNOT SEND OFFLINESHOP PACKET : SUBHEADER %d - pack",pack.subheader);
		return;
	}
}

void CPythonNetworkStream::SendIkarusShopSafeboxOpen()
{
	TPacketCGNewOfflineShop pack;
	pack.header	= HEADER_CG_NEW_OFFLINESHOP;
	pack.subheader	= ikashop::SUBHEADER_CG_SHOP_SAFEBOX_OPEN;
	pack.size		= sizeof(pack);

	if (!Send(sizeof(pack), &pack))
	{
		TraceError("CANNOT SEND OFFLINESHOP PACKET : SUBHEADER %d - pack",pack.subheader);
		return;
	}
}

void CPythonNetworkStream::SendIkarusShopSafeboxGetItem(DWORD dwItemID)
{
	TPacketCGNewOfflineShop pack;
	pack.header	= HEADER_CG_NEW_OFFLINESHOP;
	pack.subheader	= ikashop::SUBHEADER_CG_SHOP_SAFEBOX_GET_ITEM;
	pack.size = sizeof(pack) + sizeof(ikashop::TSubPacketCGShopSafeboxGetItem);

	ikashop::TSubPacketCGShopSafeboxGetItem subpack;
	subpack.itemid = dwItemID;

	if (!Send(sizeof(pack), &pack))
	{
		TraceError("CANNOT SEND OFFLINESHOP PACKET : SUBHEADER %d - pack",pack.subheader);
		return;
	}

	if(!Send(sizeof(subpack), &subpack))
	{
		TraceError("CANNOT SEND OFFLINESHOP PACKET : SUBHEADER %d - subpack ",pack.subheader);
		return;
	}
}

void CPythonNetworkStream::SendIkarusShopSafeboxGetValutes()
{
	TPacketCGNewOfflineShop pack;
	pack.header	= HEADER_CG_NEW_OFFLINESHOP;
	pack.subheader = ikashop::SUBHEADER_CG_SHOP_SAFEBOX_GET_VALUTES;
	pack.size = sizeof(pack);

	if (!Send(sizeof(pack), &pack))
		TraceError("CANNOT SEND OFFLINESHOP PACKET : SUBHEADER %d - pack",pack.subheader);
}

void CPythonNetworkStream::SendIkarusShopSafeboxClose()
{
	TPacketCGNewOfflineShop pack;
	pack.header	= HEADER_CG_NEW_OFFLINESHOP;
	pack.subheader	= ikashop::SUBHEADER_CG_SHOP_SAFEBOX_CLOSE;
	pack.size		= sizeof(pack);

	if (!Send(sizeof(pack), &pack))
	{
		TraceError("CANNOT SEND OFFLINESHOP PACKET : SUBHEADER %d - pack",pack.subheader);
		return;
	}
}

void CPythonNetworkStream::SendIkarusShopAuctionListRequest()
{
	TPacketCGNewOfflineShop pack;
	pack.header	= HEADER_CG_NEW_OFFLINESHOP;
	pack.subheader	= ikashop::SUBHEADER_CG_AUCTION_LIST_REQUEST;
	pack.size		= sizeof(pack);

	if (!Send(sizeof(pack), &pack))
	{
		TraceError("CANNOT SEND OFFLINESHOP PACKET : SUBHEADER %d - pack",pack.subheader);
		return;
	}
}

void CPythonNetworkStream::SendIkarusShopAuctionOpen(DWORD dwOwnerID)
{
	TPacketCGNewOfflineShop pack;
	pack.header	= HEADER_CG_NEW_OFFLINESHOP;
	pack.subheader	= ikashop::SUBHEADER_CG_AUCTION_OPEN_REQUEST;
	pack.size		= sizeof(pack) + sizeof(ikashop::TSubPacketCGAuctionOpenRequest);

	ikashop::TSubPacketCGAuctionOpenRequest subpack;
	subpack.ownerid = dwOwnerID;


	if (!Send(sizeof(pack), &pack))
	{
		TraceError("CANNOT SEND OFFLINESHOP PACKET : SUBHEADER %d - pack",pack.subheader);
		return;
	}
	
	if (!Send(sizeof(subpack), &subpack))
	{
		TraceError("CANNOT SEND OFFLINESHOP PACKET : SUBHEADER %d - subpack",pack.subheader);
		return;
	}
}

void CPythonNetworkStream::SendIkarusShopAuctionAddOffer(DWORD dwOwnerID, const ikashop::TPriceInfo& price)
{
	TPacketCGNewOfflineShop pack;
	pack.header	= HEADER_CG_NEW_OFFLINESHOP;
	pack.subheader	= ikashop::SUBHEADER_CG_AUCTION_ADD_OFFER;
	pack.size		= sizeof(pack) + sizeof(ikashop::TSubPacketCGAuctionAddOffer);

	ikashop::TSubPacketCGAuctionAddOffer subpack;
	subpack.ownerid = dwOwnerID;
	subpack.price = price;

	if (!Send(sizeof(pack), &pack))
	{
		TraceError("CANNOT SEND OFFLINESHOP PACKET : SUBHEADER %d - pack",pack.subheader);
		return;
	}

	if (!Send(sizeof(subpack), &subpack))
	{
		TraceError("CANNOT SEND OFFLINESHOP PACKET : SUBHEADER %d - subpack",pack.subheader);
		return;
	}
}

void CPythonNetworkStream::SendIkarusShopAuctionExitFrom(DWORD dwOwnerID)
{
	TPacketCGNewOfflineShop pack;
	pack.header	= HEADER_CG_NEW_OFFLINESHOP;
	pack.subheader = ikashop::SUBHEADER_CG_EXIT_FROM_AUCTION;
	pack.size = sizeof(pack) + sizeof(ikashop::TSubPacketCGAuctionExitFrom);

	ikashop::TSubPacketCGAuctionExitFrom subpack;
	subpack.ownerid = dwOwnerID;
	
	if (!Send(sizeof(pack), &pack))
	{
		TraceError("CANNOT SEND OFFLINESHOP PACKET : SUBHEADER %d - pack",pack.subheader);
		return;
	}

	if (!Send(sizeof(subpack), &subpack))
	{
		TraceError("CANNOT SEND OFFLINESHOP PACKET : SUBHEADER %d - subpack",pack.subheader);
		return;
	}
}

void CPythonNetworkStream::SendIkarusShopAuctionCreate(const TItemPos& pos, const ikashop::TPriceInfo& price)
{
	TPacketCGNewOfflineShop pack;
	pack.header = HEADER_CG_NEW_OFFLINESHOP;
	pack.subheader	= ikashop::SUBHEADER_CG_CREATE_AUCTION;
	pack.size = sizeof(pack) + sizeof(ikashop::TSubPacketCGAuctionCreate);

	ikashop::TSubPacketCGAuctionCreate subpack;
	subpack.pos = pos;
	subpack.startprice = price;

	if (!Send(sizeof(pack), &pack))
	{
		TraceError("CANNOT SEND OFFLINESHOP PACKET : SUBHEADER %d - pack",pack.subheader);
		return;
	}

	if (!Send(sizeof(subpack), &subpack))
	{
		TraceError("CANNOT SEND OFFLINESHOP PACKET : SUBHEADER %d - subpack",pack.subheader);
		return;
	}
}

void CPythonNetworkStream::SendIkarusShopMyAuctionOpen()
{
	TPacketCGNewOfflineShop pack{};
	pack.header	= HEADER_CG_NEW_OFFLINESHOP;
	pack.subheader = ikashop::SUBHEADER_CG_MY_AUCTION_OPEN_REQUEST;
	pack.size = sizeof(pack);

	if (!Send(sizeof(pack), &pack))
	{
		TraceError("CANNOT SEND OFFLINESHOP PACKET : SUBHEADER %d - pack",pack.subheader);
		return;
	}
}

void CPythonNetworkStream::SendIkarusShopMyAuctionClose()
{
	TPacketCGNewOfflineShop pack;
	pack.header	= HEADER_CG_NEW_OFFLINESHOP;
	pack.subheader = ikashop::SUBHEADER_CG_MY_AUCTION_CLOSE;
	pack.size = sizeof(pack);

	if (!Send(sizeof(pack), &pack))
	{
		TraceError("CANNOT SEND OFFLINESHOP PACKET : SUBHEADER %d - pack",pack.subheader);
		return;
	}
}

void CPythonNetworkStream::SendIkarusShopMyAuctionCancel()
{
	TPacketCGNewOfflineShop pack;
	pack.header = HEADER_CG_NEW_OFFLINESHOP;
	pack.subheader = ikashop::SUBHEADER_CG_MY_AUCTION_CANCEL;
	pack.size = sizeof(pack);

	if (!Send(sizeof(pack), &pack))
	{
		TraceError("CANNOT SEND OFFLINESHOP PACKET : SUBHEADER %d - pack", pack.subheader);
		return;
	}
}

void CPythonNetworkStream::SendIkarusMyShopCloseBoard()
{
	if(m_strPhase != "Game")
		return;

	TPacketCGNewOfflineShop pack;
	pack.header	= HEADER_CG_NEW_OFFLINESHOP;
	pack.subheader = ikashop::SUBHEADER_CG_CLOSE_MY_SHOP_BOARD;
	pack.size = sizeof(pack);

	if (!Send(sizeof(pack), &pack))
	{
		TraceError("CANNOT SEND OFFLINESHOP PACKET : SUBHEADER %d - pack",pack.subheader);
		return;
	}
}

void CPythonNetworkStream::SendIkarusOffersListClose()
{
	if (m_strPhase != "Game")
		return;

	TPacketCGNewOfflineShop pack;
	pack.header = HEADER_CG_NEW_OFFLINESHOP;
	pack.subheader = ikashop::SUBHEADER_CG_CLOSE_OFFER_LIST;
	pack.size = sizeof(pack);

	if (!Send(sizeof(pack), &pack))
	{
		TraceError("CANNOT SEND OFFLINESHOP PACKET : SUBHEADER %d - pack", pack.subheader);
		return;
	}
}

void CPythonNetworkStream::SendIkarusCloseShopGuestBoard()
{
	if (m_strPhase != "Game")
		return;

	TPacketCGNewOfflineShop pack;
	pack.header = HEADER_CG_NEW_OFFLINESHOP;
	pack.subheader = ikashop::SUBHEADER_CG_CLOSE_SHOP_GUEST;
	pack.size = sizeof(pack);

	if (!Send(sizeof(pack), &pack))
	{
		TraceError("CANNOT SEND OFFLINESHOP PACKET : SUBHEADER %d - pack", pack.subheader);
		return;
	}
}

#ifdef EXTEND_IKASHOP_PRO
void CPythonNetworkStream::SendIkarusNotificationListRequest()
{
	TPacketCGNewOfflineShop pack;
	pack.header = HEADER_CG_NEW_OFFLINESHOP;
	pack.subheader = ikashop::SUBHEADER_CG_NOTIFICATION_LIST_REQUEST;
	pack.size = sizeof(pack);

	if (!Send(sizeof(pack), &pack))
	{
		TraceError("CANNOT SEND OFFLINESHOP PACKET : SUBHEADER %d - pack", pack.subheader);
		return;
	}
}

void CPythonNetworkStream::SendIkarusNotificationListClose()
{
	TPacketCGNewOfflineShop pack;
	pack.header = HEADER_CG_NEW_OFFLINESHOP;
	pack.subheader = ikashop::SUBHEADER_CG_NOTIFICATION_LIST_CLOSE;
	pack.size = sizeof(pack);

	if (!Send(sizeof(pack), &pack))
	{
		TraceError("CANNOT SEND OFFLINESHOP PACKET : SUBHEADER %d - pack", pack.subheader);
		return;
	}
}
#endif

#ifdef EXTEND_IKASHOP_ULTIMATE
void CPythonNetworkStream::SendPriceAverageRequest(DWORD vnum, DWORD count)
{
	TPacketCGNewOfflineShop pack;
	pack.header = HEADER_CG_NEW_OFFLINESHOP;
	pack.subheader = ikashop::SUBHEADER_CG_PRICE_AVERAGE_REQUEST;
	pack.size = sizeof(pack) + sizeof(ikashop::TSubPacketCGPriceAverageRequest);

	ikashop::TSubPacketCGPriceAverageRequest subpack{};
	subpack.vnum = vnum;
	subpack.count = count;

	if (!Send(sizeof(pack), &pack))
	{
		TraceError("CANNOT SEND OFFLINESHOP PACKET : SUBHEADER %d - pack", pack.subheader);
		return;
	}

	if (!Send(sizeof(subpack), &subpack))
	{
		TraceError("CANNOT SEND OFFLINESHOP PACKET : SUBHEADER %d - pack", pack.subheader);
		return;
	}
}

void CPythonNetworkStream::SendShopDecorationUsage(int index, const char* name)
{
	TPacketCGNewOfflineShop pack;
	pack.header = HEADER_CG_NEW_OFFLINESHOP;
	pack.subheader = ikashop::SUBHEADER_CG_SHOP_DECORATION_USE;
	pack.size = sizeof(pack) + sizeof(ikashop::TSubPacketCGShopDecorationUse);

	ikashop::TSubPacketCGShopDecorationUse subpack{};
	subpack.index = index;
	if (name && name[0])
		strncpy(subpack.name, name, sizeof(subpack.name) - 1);

	if (!Send(sizeof(pack), &pack))
	{
		TraceError("CANNOT SEND OFFLINESHOP PACKET : SUBHEADER %d - pack", pack.subheader);
		return;
	}

	if (!Send(sizeof(subpack), &subpack))
	{
		TraceError("CANNOT SEND OFFLINESHOP PACKET : SUBHEADER %d - pack", pack.subheader);
		return;
	}
}

void CPythonNetworkStream::SendShopMoveItem(int srcPos, int destPos)
{
	TPacketCGNewOfflineShop pack;
	pack.header = HEADER_CG_NEW_OFFLINESHOP;
	pack.subheader = ikashop::SUBHEADER_CG_SHOP_MOVE_ITEM;
	pack.size = sizeof(pack) + sizeof(ikashop::TSubPacketCGShopMoveItem);

	ikashop::TSubPacketCGShopMoveItem subpack{};
	subpack.srcPos = srcPos;
	subpack.destPos = destPos;

	if (!Send(sizeof(pack), &pack))
	{
		TraceError("CANNOT SEND OFFLINESHOP PACKET : SUBHEADER %d - pack", pack.subheader);
		return;
	}

	if (!Send(sizeof(subpack), &subpack))
	{
		TraceError("CANNOT SEND OFFLINESHOP PACKET : SUBHEADER %d - pack", pack.subheader);
		return;
	}
}
#endif

#ifdef USE_OFFLINESHOP_SEARCH_V2
void CPythonNetworkStream::SendShopSearchOpen(const ikashop::TFilterInfo tmp)
{
    if (m_strPhase != "Game")
    {
        return;
    }

    CPythonIkarusShop::Instance().ClearShopSearchHiddenIds();

    TPacketCGNewOfflineShop p;
    p.header = HEADER_CG_NEW_OFFLINESHOP;
    p.subheader = ikashop::SUBHEADER_CG_SHOP_SEARCH_OPEN;
    p.size = sizeof(TPacketCGNewOfflineShop) + sizeof(ikashop::TSubPacketCGFilterRequest);

    ikashop::TSubPacketCGFilterRequest p2;
    p2.filter = tmp;

    if (!Send(sizeof(TPacketCGNewOfflineShop), &p))
    {
        TraceError("Cannot send offlineshop packet: subheader %u - p.", p.subheader);
        return;
    }

    if (!Send(sizeof(ikashop::TSubPacketCGFilterRequest), &p2))
    {
        TraceError("Cannot send offlineshop packet: subheader %u - idx.", p.subheader);
        return;
    }
}

void CPythonNetworkStream::SendShopSearchChangePage(const int32_t pageidx)
{
    if (m_strPhase != "Game")
    {
        return;
    }

    TPacketCGNewOfflineShop p;
    p.header = HEADER_CG_NEW_OFFLINESHOP;
    p.subheader = ikashop::SUBHEADER_CG_SHOP_SEARCH_CHANGE_PAGE;
    p.size = sizeof(TPacketCGNewOfflineShop) + sizeof(int32_t);

    if (!Send(sizeof(TPacketCGNewOfflineShop), &p))
    {
        TraceError("Cannot send offlineshop packet: subheader %u - p.", p.subheader);
        return;
    }

    if (!Send(sizeof(int32_t), &pageidx))
    {
        TraceError("Cannot send offlineshop packet: subheader %u - idx.", p.subheader);
        return;
    }
}

void CPythonNetworkStream::SendShopSearchBuyItem(const std::vector<ikashop::TSubPacketCGShopBuyItem>& vecItems)
{
    if (m_strPhase != "Game")
    {
        return;
    }

    const size_t count = vecItems.size();
    if (count > OFFLINESHOP_MAX_ITEM_PER_SEARCH_PAGE)
    {
        return;
    }

    TPacketCGNewOfflineShop p;
    p.header = HEADER_CG_NEW_OFFLINESHOP;
    p.subheader = ikashop::SUBHEADER_CG_SHOP_SEARCH_BUY_ITEM;
    p.size = sizeof(TPacketCGNewOfflineShop) + sizeof(size_t) + (sizeof(ikashop::TSubPacketCGShopBuyItem) * count);

    if (!Send(sizeof(TPacketCGNewOfflineShop), &p))
    {
        TraceError("Cannot send offlineshop packet: subheader %u - p.", p.subheader);
        return;
    }

    if (!Send(sizeof(size_t), &count))
    {
        TraceError("Cannot send offlineshop packet: subheader %u - p.", p.subheader);
        return;
    }

    for (size_t i = 0; i < count; i++)
    {
        const ikashop::TSubPacketCGShopBuyItem& item = vecItems[i];

        if (!Send(sizeof(ikashop::TSubPacketCGShopBuyItem), &item))
        {
            TraceError("Cannot send offlineshop packet: subheader %u - p.", p.subheader);
            return;
        }
    }
}

bool CPythonNetworkStream::RecvShopSearchResult()
{
    ikashop::TGCShopSearchPacket p;
    if(!Recv(sizeof(ikashop::TGCShopSearchPacket), &p))
    {
        TraceError("Cannot recv TGCShopSearchPacket.");
        return false;
    }

    if(!ValidateOfflineshopRecvCount(p.itemcount, static_cast<DWORD>(OFFLINESHOP_MAX_ITEM_PER_SEARCH_PAGE), "search result"))
        return false;

    auto& offshopMgr = CPythonIkarusShop::Instance();
    offshopMgr.ClearShopSearchItem();

    if (p.itemcount > 0)
    {
        std::vector<ikashop::TSearchResultInfo> items(static_cast<size_t>(p.itemcount));
        if(!Recv(items.size() * sizeof(items[0]), items.data()))
        {
            TraceError("Cannot recv TSearchResultInfo.");
            return false;
        }

        CPythonIkarusShop::Instance().ShopFilterResult(items);
    }

    offshopMgr.SetShopSearchItemPageData(p.page, p.pagecount);

    RefreshShopSearchNow();
    return true;
}
#endif
#endif
