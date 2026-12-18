int main(){int checks=0;UINT32 nextParent=1;auto yes=[&](bool ok){checks++;if(!ok)throw std::runtime_error("production split assertion "+std::to_string(checks));};
 for(UINT32 count=2;count<=45;count++)for(UINT32 buy=1;buy<count;buy++)for(int fault=0;fault<=4;fault++){
  CAuctionMgr manager;auto& sql=CManageServer::GetInstance().sql;sql=FakeSql{};const UINT32 parentID=nextParent++;Auction* parent=manager.m_AuctionPool.New(parentID);parent->m_dwAuctionID=parentID;parent->m_dwSellerRoleID=500;parent->m_iteminfo={123456,21001,INT32(count),100,0};parent->m_llPrice=parent->m_llBuyoutPrice=count*137;parent->m_llDepositPrice=137;
  DbRow row;row.status=1;row.price=count*137;row.item=parent->m_iteminfo;sql.db[parentID]=row;sql.fail=fault;
  const auto initialGuid=parent->m_iteminfo.guid;int result=manager.SplitGmmSale(parent,700,buy,INT64(buy)*137);
  if(fault){yes(result!=errSuccess);yes(parent->m_iteminfo.m_nCurDur==INT32(count));yes(manager.delivered==0);result=manager.SplitGmmSale(parent,700,buy,INT64(buy)*137);}
  yes(result==errSuccess);yes(parent->m_iteminfo.guid==initialGuid);yes(parent->m_iteminfo.m_nCurDur==INT32(count-buy));yes(parent->m_llBuyoutPrice==INT64(count-buy)*137);yes(manager.delivered==1);yes(sql.commits==1&&sql.reserves==1);yes(sql.db[parentID].item.m_nCurDur==INT32(count-buy));
  auto& list=manager.m_role_selling_auction_list[500];yes(list.size()==1);auto* child=list.front();yes(child->m_dwBuyerRoleID==700&&child->m_iteminfo.m_nCurDur==INT32(buy));yes(child->m_dwAuctionID!=parentID&&child->m_llPrice==INT64(buy)*137);
 }
 {CAuctionMgr manager;auto& sql=CManageServer::GetInstance().sql;sql=FakeSql{};Auction* parent=manager.m_AuctionPool.New(nextParent++);parent->m_dwAuctionID=nextParent-1;parent->m_iteminfo={777,21001,10,100,0};parent->m_llPrice=parent->m_llBuyoutPrice=1000;
  yes(manager.SplitGmmSale(parent,700,0,0)!=errSuccess);yes(manager.SplitGmmSale(parent,700,10,1000)!=errSuccess);yes(manager.SplitGmmSale(parent,700,3,299)!=errSuccess);parent->m_iteminfo.bind=1;yes(manager.SplitGmmSale(parent,700,3,300)!=errSuccess);yes(sql.reserves==0&&sql.commits==0&&manager.delivered==0);
 }
 std::printf("Actual extracted SplitGmmSale: %d assertions passed; stub SQL/mail, no WS or GUI claim\n",checks);
}
