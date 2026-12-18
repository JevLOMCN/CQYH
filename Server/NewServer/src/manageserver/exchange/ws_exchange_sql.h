#pragma once
#include "manageserver.h"
#include "mail/mail.h"
#include <string>
#include <cstring>

// Dedicated connection: no generic SQL-worker retries or reconnections inside
// a transaction. COMMIT ambiguity closes trading until a normal reload.
namespace WsExchange {
// This TU intentionally executes ordinary literals as GBK. SQL mail callers
// use explicit u8 literals so text is UTF8 before it reaches this API.
inline const char* Utf8(const char8_t* value) { return reinterpret_cast<const char*>(value); }
class Sql {
    MYSQL* db_ = nullptr;
public:
    bool ready = false;
    bool ambiguous = false;
    Sql() {
        const auto* c = CManageServer::GetInstance().GetDBSetting();
        db_ = mysql_init(nullptr);
        if (!db_) return;
        unsigned timeout = 5;
        mysql_options(db_, MYSQL_OPT_CONNECT_TIMEOUT, &timeout);
        mysql_options(db_, MYSQL_OPT_READ_TIMEOUT, &timeout);
        mysql_options(db_, MYSQL_OPT_WRITE_TIMEOUT, &timeout);
        mysql_options(db_, MYSQL_SET_CHARSET_NAME, c->szCharSet);
        if (!mysql_real_connect(db_, c->szServerAddr, c->szLoginName,
            c->szPassword, c->szDBName, c->dwServerPort, nullptr, 0)) return;
        if (!Run("SELECT COUNT(*) FROM information_schema.TABLES WHERE TABLE_SCHEMA=DATABASE() AND TABLE_NAME IN ('exchange_order','exchange_log','mail') AND ENGINE='InnoDB'","schema_check")) return;
        auto* result = mysql_store_result(db_);
        if (!result) return;
        const auto row = mysql_fetch_row(result);
        ready = row && row[0] && std::strcmp(row[0], "3") == 0;
        mysql_free_result(result);
    }
    ~Sql() { if (db_) mysql_close(db_); }
    bool Run(const std::string& sql, const char* stage="statement") {
        if (!db_ || mysql_real_query(db_, sql.data(), static_cast<unsigned long>(sql.size()))) {
            const unsigned code=db_ ? mysql_errno(db_) : 0;
            // Do not log SQL, email content, role names or connection details.
            // Only fixed schema names are admitted from the server error text.
            const char* column="unknown";
            if(db_&&code==1048) {
                const char* error=mysql_error(db_);
                for(const char* known:{"MailSubject","MailContent","MailTime","Attach","GroupID","MailID","ReceiverRoleID"}) {
                    const std::string token=std::string("Column '")+known+"'";
                    if(error&&std::strstr(error,token.c_str())){column=known;break;}
                }
            }
            const char* reason=code==1048 ? "null_not_allowed" :
                code==1366 ? "incorrect_string_value" : code==1300 ? "invalid_character_string" : "sql_error";
            CRI("WS gold exchange SQL failed (no automatic retry), stage=%s code=%u column=%s reason=%s",stage,code,column,reason);
            return false;
        }
        return true;
    }
    bool Begin() { return ready && Run("START TRANSACTION","begin"); }
    bool Rollback() { if (!Run("ROLLBACK","rollback")) ambiguous = true; return !ambiguous; }
    bool Commit() { if (!Run("COMMIT","commit")) { ambiguous = true; return false; } return true; }
    static std::string Hex(const void* data, size_t length) {
        static const char digits[] = "0123456789abcdef";
        std::string out = "0x";
        const auto* bytes = static_cast<const unsigned char*>(data);
        for (size_t i=0;i<length;++i) { out+=digits[bytes[i]>>4];out+=digits[bytes[i]&15]; }
        return out;
    }
    bool Update(const Order* order, int count, int money, unsigned status) {
        return Run("UPDATE exchange_order SET CurCount=" + std::to_string(count) +
            ",CurMoney=" + std::to_string(money) + ",OrderStatus=" + std::to_string(status) +
            " WHERE OrderID=" + std::to_string(order->m_qwOrderID) + " AND OrderStatus=1 AND CurCount=" +
            std::to_string(order->m_nCurCount) + " AND CurMoney=" + std::to_string(order->m_nCurMoney),"order_update") && mysql_affected_rows(db_) == 1;
    }
    // Text is already UTF8, independently of the connection's legacy charset.
    std::string Text(const char* value) { return "CONVERT(" + Hex(value,strlen(value)) + " USING utf8mb4)"; }
    static bool ValidUtf8(const char* value, size_t capacity) {
        if(!value)return false;
        const auto* end=static_cast<const char*>(std::memchr(value,0,capacity));
        if(!end)return false;
        const int length=static_cast<int>(end-value);
        return !length||MultiByteToWideChar(CP_UTF8,MB_ERR_INVALID_CHARS,value,length,nullptr,0)>0;
    }
    bool Mail(unsigned group, const MailInfo* mail) {
        if (!mail) return true;
        if(!ValidUtf8(mail->szMailSubject,sizeof(mail->szMailSubject))||
           !ValidUtf8(mail->szMailContent,sizeof(mail->szMailContent))) {
            CRI("WS gold exchange SQL failed (no automatic retry), stage=mail_text code=0 column=MailSubject_or_MailContent reason=invalid_utf8");
            return false;
        }
        return Run("INSERT INTO mail (GroupID,MailID,MailTime,SenderRoleID,ReceiverRoleID,MailType,IsNew,AttachLocked,MailSubject,MailContent,AttachType,Attach) VALUES (" +
            std::to_string(group) + "," + std::to_string(mail->dwMailID) + ",FROM_UNIXTIME(" +
            std::to_string(mail->dwMailTime) + "),0," + std::to_string(mail->dwReceiverRoleID) + "," +
            std::to_string(mail->byMailType) + ",1,0," + Text(mail->szMailSubject) + "," +
            Text(mail->szMailContent) + "," + std::to_string(mail->ma.byAttachType) + "," +
            Hex(mail->ma.buffer,mail->ma.byAttachLen) + ")","mail_insert");
    }
};
}
