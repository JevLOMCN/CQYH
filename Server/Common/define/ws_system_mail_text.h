#pragma once
#include <cstring>
#include <string>
namespace cqyh { namespace system_mail {
inline std::string Subject(const char* text){
 if(!text)return {};
 struct Prefix{const char* en;const char8_t* zh;};
 static const Prefix prefixes[]={{"GMM refund #",u8"交易退款 #"},{"GMM item #",u8"购买物品 #"},{"GMM proceeds #",u8"出售收益 #"}};
 for(const auto& r:prefixes)if(std::strncmp(text,r.en,std::strlen(r.en))==0)
  return std::string(reinterpret_cast<const char*>(r.zh))+(text+std::strlen(r.en));
 if(std::strcmp(text,"GMM listing fee refund")==0)return reinterpret_cast<const char*>(u8"上架手续费退回");
 if(std::strcmp(text,"Auction System Error")==0||std::strcmp(text,"Auction System Error Pay For Money")==0)return reinterpret_cast<const char*>(u8"寄售异常退回");
 if(std::strcmp(text,"Exchange System Error")==0)return reinterpret_cast<const char*>(u8"兑换异常退回");
 if(std::strcmp(text,"exchange buy success")==0)return reinterpret_cast<const char*>(u8"兑换购买成功");
 if(std::strcmp(text,"exchange sell success")==0)return reinterpret_cast<const char*>(u8"兑换出售成功");
 if(std::strcmp(text,"exchange failed")==0)return reinterpret_cast<const char*>(u8"兑换失败");
 return text;
}
inline bool SameSubject(const char* saved,const char* expected){
 return saved&&expected&&(std::strcmp(saved,expected)==0||Subject(saved)==Subject(expected));
}
inline const char* Content(const char* text){
 struct Translation{const char* en;const char8_t* zh;};
 static const Translation rows[]={
 {"GMM order could not be completed; full ingot payment returned.",u8"交易未能完成，已全额退回支付的元宝，请领取附件。"},
 {"GMM purchase completed. Claim the original item attachment.",u8"购买成功，请领取附件中的原物品。"},
 {"GMM sale completed. Proceeds include the5% transaction fee deduction.",u8"物品出售成功，已扣除5%交易手续费，请领取附件中的元宝收益。"},
 {"Listing failed; the original item and listing fee have been returned.",u8"上架失败，原物品及上架手续费已退回，请查收附件。"},
 {"exchange buy success",u8"兑换购买成功，请领取附件。"},
 {"exchange sell success",u8"兑换出售成功，请领取附件收益。"},
 {"exchange failed",u8"兑换未能完成，原支付已退回，请查收附件。"},
 {"Unknown Mail Content",u8"系统物品已通过邮件发送，请查收附件。"},
 };
 for(const auto& r:rows)if(text&&std::strcmp(text,r.en)==0)return reinterpret_cast<const char*>(r.zh);
 return text;
}
}}
