-- MySQL dump 10.13  Distrib 26.10.0, for Win64 (x86_64)
--
-- Host: 127.0.0.1    Database: cqyh_name
-- ------------------------------------------------------
-- Server version	26.10.0

/*!40101 SET @OLD_CHARACTER_SET_CLIENT=@@CHARACTER_SET_CLIENT */;
/*!40101 SET @OLD_CHARACTER_SET_RESULTS=@@CHARACTER_SET_RESULTS */;
/*!40101 SET @OLD_COLLATION_CONNECTION=@@COLLATION_CONNECTION */;
/*!50503 SET NAMES utf8mb4 */;
/*!40103 SET @OLD_TIME_ZONE=@@TIME_ZONE */;
/*!40103 SET TIME_ZONE='+00:00' */;
/*!40014 SET @OLD_UNIQUE_CHECKS=@@UNIQUE_CHECKS, UNIQUE_CHECKS=0 */;
/*!40014 SET @OLD_FOREIGN_KEY_CHECKS=@@FOREIGN_KEY_CHECKS, FOREIGN_KEY_CHECKS=0 */;
/*!40101 SET @OLD_SQL_MODE=@@SQL_MODE, SQL_MODE='NO_AUTO_VALUE_ON_ZERO' */;
/*!40111 SET @OLD_SQL_NOTES=@@SQL_NOTES, SQL_NOTES=0 */;

--
-- Current Database: `cqyh_name`
--

CREATE DATABASE /*!32312 IF NOT EXISTS*/ `cqyh_name` /*!40100 DEFAULT CHARACTER SET utf8mb4 COLLATE utf8mb4_general_ci */ /*!80016 DEFAULT ENCRYPTION='N' */;

USE `cqyh_name`;

--
-- Table structure for table `arena`
--

DROP TABLE IF EXISTS `arena`;
/*!40101 SET @saved_cs_client     = @@character_set_client */;
/*!50503 SET character_set_client = utf8mb4 */;
CREATE TABLE `arena` (
  `GroupID` tinyint unsigned NOT NULL,
  `Fund` bigint unsigned DEFAULT NULL,
  `Rank` blob
) ENGINE=InnoDB DEFAULT CHARSET=utf8mb4 COLLATE=utf8mb4_general_ci ROW_FORMAT=DYNAMIC;
/*!40101 SET character_set_client = @saved_cs_client */;

--
-- Table structure for table `auction`
--

DROP TABLE IF EXISTS `auction`;
/*!40101 SET @saved_cs_client     = @@character_set_client */;
/*!50503 SET character_set_client = utf8mb4 */;
CREATE TABLE `auction` (
  `GroupID` tinyint unsigned NOT NULL,
  `AuctionID` int unsigned NOT NULL,
  `Seller` int unsigned NOT NULL,
  `Buyer` int unsigned NOT NULL,
  `Price` bigint NOT NULL,
  `BuyoutPrice` bigint NOT NULL,
  `DepositPrice` bigint NOT NULL,
  `StartTime` datetime NOT NULL,
  `FinishTime` datetime NOT NULL,
  `Open` tinyint unsigned NOT NULL,
  `AuctionStatus` tinyint unsigned NOT NULL,
  `ItemBuffer` varbinary(64) NOT NULL,
  `ItemDetail` varchar(1024) CHARACTER SET utf8mb4 COLLATE utf8mb4_general_ci NOT NULL DEFAULT '',
  PRIMARY KEY (`AuctionID`) USING BTREE
) ENGINE=InnoDB DEFAULT CHARSET=utf8mb4 COLLATE=utf8mb4_general_ci ROW_FORMAT=DYNAMIC;
/*!40101 SET character_set_client = @saved_cs_client */;

--
-- Table structure for table `auction_deposit`
--

DROP TABLE IF EXISTS `auction_deposit`;
/*!40101 SET @saved_cs_client     = @@character_set_client */;
/*!50503 SET character_set_client = utf8mb4 */;
CREATE TABLE `auction_deposit` (
  `GroupID` tinyint unsigned NOT NULL,
  `AuctionID` int unsigned NOT NULL,
  `RoleID` int unsigned NOT NULL,
  `DepositPrice` bigint NOT NULL,
  PRIMARY KEY (`AuctionID`,`RoleID`) USING BTREE
) ENGINE=InnoDB DEFAULT CHARSET=utf8mb4 COLLATE=utf8mb4_general_ci ROW_FORMAT=DYNAMIC;
/*!40101 SET character_set_client = @saved_cs_client */;

--
-- Table structure for table `exchange_history`
--

DROP TABLE IF EXISTS `exchange_history`;
/*!40101 SET @saved_cs_client     = @@character_set_client */;
/*!50503 SET character_set_client = utf8mb4 */;
CREATE TABLE `exchange_history` (
  `GroupID` tinyint unsigned NOT NULL,
  `HistoryTime` datetime NOT NULL,
  `Open` int NOT NULL,
  `Close` int NOT NULL,
  `High` int NOT NULL,
  `Low` int NOT NULL,
  `Volume` int NOT NULL,
  `TotalPrice` bigint NOT NULL,
  PRIMARY KEY (`GroupID`,`HistoryTime`) USING BTREE
) ENGINE=InnoDB DEFAULT CHARSET=utf8mb4 COLLATE=utf8mb4_general_ci ROW_FORMAT=DYNAMIC;
/*!40101 SET character_set_client = @saved_cs_client */;

--
-- Table structure for table `exchange_log`
--

DROP TABLE IF EXISTS `exchange_log`;
/*!40101 SET @saved_cs_client     = @@character_set_client */;
/*!50503 SET character_set_client = utf8mb4 */;
CREATE TABLE `exchange_log` (
  `GroupID` tinyint unsigned NOT NULL,
  `ExchangeTime` datetime NOT NULL,
  `SellerRoleID` int unsigned NOT NULL,
  `SellerOrderID` bigint unsigned NOT NULL,
  `BuyerRoleID` int unsigned NOT NULL,
  `BuyerOrderID` bigint unsigned NOT NULL,
  `Price` int NOT NULL,
  `Count` int NOT NULL,
  KEY `IdxExchangeTime` (`ExchangeTime`) USING BTREE,
  KEY `IdxGroupID` (`GroupID`) USING BTREE
) ENGINE=InnoDB DEFAULT CHARSET=utf8mb4 COLLATE=utf8mb4_general_ci ROW_FORMAT=DYNAMIC;
/*!40101 SET character_set_client = @saved_cs_client */;

--
-- Table structure for table `exchange_order`
--

DROP TABLE IF EXISTS `exchange_order`;
/*!40101 SET @saved_cs_client     = @@character_set_client */;
/*!50503 SET character_set_client = utf8mb4 */;
CREATE TABLE `exchange_order` (
  `GroupID` tinyint unsigned NOT NULL,
  `OrderID` bigint unsigned NOT NULL,
  `OrderTime` datetime NOT NULL,
  `OrderType` tinyint unsigned NOT NULL,
  `OrderStatus` tinyint unsigned NOT NULL,
  `RoleID` int unsigned NOT NULL,
  `Price` int NOT NULL,
  `Count` int NOT NULL,
  `CurCount` int NOT NULL,
  `CurMoney` int NOT NULL,
  `BillingOrderID` varchar(32) CHARACTER SET utf8mb4 COLLATE utf8mb4_general_ci NOT NULL,
  PRIMARY KEY (`OrderID`) USING BTREE,
  KEY `IdxGroupID` (`GroupID`) USING BTREE,
  KEY `IdxOrderTime` (`OrderTime`) USING BTREE,
  KEY `IdxRoleID` (`RoleID`) USING BTREE,
  KEY `IdxOrderStatus` (`OrderStatus`) USING BTREE
) ENGINE=InnoDB DEFAULT CHARSET=utf8mb4 COLLATE=utf8mb4_general_ci ROW_FORMAT=DYNAMIC;
/*!40101 SET character_set_client = @saved_cs_client */;

--
-- Table structure for table `friend`
--

DROP TABLE IF EXISTS `friend`;
/*!40101 SET @saved_cs_client     = @@character_set_client */;
/*!50503 SET character_set_client = utf8mb4 */;
CREATE TABLE `friend` (
  `GroupID` tinyint NOT NULL,
  `RoleID` int unsigned NOT NULL,
  `FriendID` int unsigned NOT NULL,
  `FriendGroup` tinyint NOT NULL,
  `CreateTime` datetime NOT NULL,
  `Intimacy` int DEFAULT '0',
  `TodayIntimacy` int DEFAULT '0',
  `IntimacyLastModifiedTime` int DEFAULT '0',
  PRIMARY KEY (`RoleID`,`FriendID`) USING BTREE,
  KEY `IDX_RoleID` (`RoleID`) USING BTREE,
  KEY `IDX_FriendID` (`FriendID`) USING BTREE
) ENGINE=InnoDB DEFAULT CHARSET=utf8mb4 COLLATE=utf8mb4_general_ci ROW_FORMAT=DYNAMIC;
/*!40101 SET character_set_client = @saved_cs_client */;

--
-- Table structure for table `gm`
--

DROP TABLE IF EXISTS `gm`;
/*!40101 SET @saved_cs_client     = @@character_set_client */;
/*!50503 SET character_set_client = utf8mb4 */;
CREATE TABLE `gm` (
  `GroupID` tinyint unsigned NOT NULL,
  `ID` bigint unsigned NOT NULL,
  `Time` datetime NOT NULL,
  PRIMARY KEY (`ID`) USING BTREE
) ENGINE=InnoDB DEFAULT CHARSET=utf8mb4 COLLATE=utf8mb4_general_ci ROW_FORMAT=DYNAMIC;
/*!40101 SET character_set_client = @saved_cs_client */;

--
-- Table structure for table `group_ms`
--

DROP TABLE IF EXISTS `group_ms`;
/*!40101 SET @saved_cs_client     = @@character_set_client */;
/*!50503 SET character_set_client = utf8mb4 */;
CREATE TABLE `group_ms` (
  `GroupID` tinyint unsigned NOT NULL,
  `RegisterIp` varchar(32) CHARACTER SET utf8mb4 COLLATE utf8mb4_general_ci NOT NULL,
  `RegisterTime` datetime NOT NULL
) ENGINE=InnoDB DEFAULT CHARSET=utf8mb4 COLLATE=utf8mb4_general_ci ROW_FORMAT=DYNAMIC;
/*!40101 SET character_set_client = @saved_cs_client */;

--
-- Table structure for table `guild`
--

DROP TABLE IF EXISTS `guild`;
/*!40101 SET @saved_cs_client     = @@character_set_client */;
/*!50503 SET character_set_client = utf8mb4 */;
CREATE TABLE `guild` (
  `GroupID` tinyint unsigned NOT NULL,
  `GuildID` int unsigned NOT NULL,
  `Version` smallint unsigned NOT NULL,
  `GuildName` varchar(25) CHARACTER SET utf8mb4 COLLATE utf8mb4_general_ci NOT NULL,
  `LeaderID` int unsigned NOT NULL,
  `CreaterName` varchar(21) CHARACTER SET utf8mb4 COLLATE utf8mb4_general_ci NOT NULL,
  `CreateTime` datetime NOT NULL,
  `DeleteTime` datetime DEFAULT NULL,
  `Announce` varchar(100) CHARACTER SET utf8mb4 COLLATE utf8mb4_general_ci NOT NULL,
  `Notice` varchar(200) CHARACTER SET utf8mb4 COLLATE utf8mb4_general_ci NOT NULL DEFAULT '',
  `MainData` blob NOT NULL,
  PRIMARY KEY (`GuildID`) USING BTREE,
  UNIQUE KEY `GuildName` (`GuildName`) USING BTREE
) ENGINE=InnoDB DEFAULT CHARSET=utf8mb4 COLLATE=utf8mb4_general_ci ROW_FORMAT=DYNAMIC;
/*!40101 SET character_set_client = @saved_cs_client */;

--
-- Table structure for table `guild_member`
--

DROP TABLE IF EXISTS `guild_member`;
/*!40101 SET @saved_cs_client     = @@character_set_client */;
/*!50503 SET character_set_client = utf8mb4 */;
CREATE TABLE `guild_member` (
  `GroupID` tinyint unsigned NOT NULL,
  `RoleID` int unsigned NOT NULL,
  `GuildID` int unsigned NOT NULL,
  `Position` tinyint unsigned NOT NULL,
  `Flag` tinyint unsigned NOT NULL,
  `Salary` int NOT NULL,
  `DrawSalaryTime` datetime NOT NULL,
  `CreateTime` datetime NOT NULL,
  `DeleteTime` datetime DEFAULT NULL,
  `Pow` int NOT NULL DEFAULT '0',
  PRIMARY KEY (`RoleID`) USING BTREE,
  KEY `guild` (`GuildID`) USING BTREE
) ENGINE=InnoDB DEFAULT CHARSET=utf8mb4 COLLATE=utf8mb4_general_ci ROW_FORMAT=DYNAMIC;
/*!40101 SET character_set_client = @saved_cs_client */;

--
-- Table structure for table `guild_war`
--

DROP TABLE IF EXISTS `guild_war`;
/*!40101 SET @saved_cs_client     = @@character_set_client */;
/*!50503 SET character_set_client = utf8mb4 */;
CREATE TABLE `guild_war` (
  `GroupID` tinyint unsigned NOT NULL,
  `IntruderID` int unsigned NOT NULL,
  `DefenderID` int unsigned NOT NULL,
  `BeginDayTime` datetime NOT NULL,
  `Result` int NOT NULL DEFAULT '0',
  KEY `IdxBeginDayTime` (`BeginDayTime`) USING BTREE
) ENGINE=InnoDB DEFAULT CHARSET=utf8mb4 COLLATE=utf8mb4_general_ci ROW_FORMAT=DYNAMIC;
/*!40101 SET character_set_client = @saved_cs_client */;

--
-- Table structure for table `logdata_accountlogin`
--

DROP TABLE IF EXISTS `logdata_accountlogin`;
/*!40101 SET @saved_cs_client     = @@character_set_client */;
/*!50503 SET character_set_client = utf8mb4 */;
CREATE TABLE `logdata_accountlogin` (
  `LogTime` datetime NOT NULL,
  `GroupID` tinyint unsigned NOT NULL,
  `AreaID` smallint NOT NULL,
  `SndaID` varchar(64) CHARACTER SET latin1 COLLATE latin1_swedish_ci NOT NULL,
  `Action` varchar(10) CHARACTER SET latin1 COLLATE latin1_swedish_ci NOT NULL,
  `IP` varchar(18) CHARACTER SET latin1 COLLATE latin1_swedish_ci NOT NULL,
  KEY `Idx_SndaID_LogTime` (`SndaID`,`LogTime`) USING BTREE
) ENGINE=InnoDB DEFAULT CHARSET=latin1 ROW_FORMAT=DYNAMIC;
/*!40101 SET character_set_client = @saved_cs_client */;

--
-- Table structure for table `mail`
--

DROP TABLE IF EXISTS `mail`;
/*!40101 SET @saved_cs_client     = @@character_set_client */;
/*!50503 SET character_set_client = utf8mb4 */;
CREATE TABLE `mail` (
  `GroupID` tinyint unsigned NOT NULL,
  `MailID` int unsigned NOT NULL,
  `MailTime` datetime NOT NULL,
  `SenderRoleID` int unsigned NOT NULL,
  `ReceiverRoleID` int unsigned NOT NULL,
  `MailType` tinyint unsigned NOT NULL,
  `IsNew` tinyint unsigned NOT NULL DEFAULT '1',
  `AttachLocked` tinyint unsigned NOT NULL DEFAULT '0',
  `MailSubject` varchar(61) CHARACTER SET utf8mb4 COLLATE utf8mb4_general_ci NOT NULL,
  `MailContent` varchar(421) CHARACTER SET utf8mb4 COLLATE utf8mb4_general_ci NOT NULL,
  `AttachType` tinyint unsigned NOT NULL,
  `Attach` binary(64) NOT NULL,
  `AttachCDTime` int DEFAULT '0',
  PRIMARY KEY (`MailID`) USING BTREE,
  KEY `IdxReceiverRoleID` (`ReceiverRoleID`) USING BTREE
) ENGINE=InnoDB DEFAULT CHARSET=utf8mb4 COLLATE=utf8mb4_general_ci ROW_FORMAT=DYNAMIC;
/*!40101 SET character_set_client = @saved_cs_client */;

--
-- Table structure for table `master`
--

DROP TABLE IF EXISTS `master`;
/*!40101 SET @saved_cs_client     = @@character_set_client */;
/*!50503 SET character_set_client = utf8mb4 */;
CREATE TABLE `master` (
  `GroupID` tinyint unsigned NOT NULL,
  `TeacherID` int unsigned NOT NULL,
  `StudentID` int unsigned NOT NULL,
  `CreateTime` datetime NOT NULL,
  `DeleteTime` datetime DEFAULT NULL,
  PRIMARY KEY (`TeacherID`,`StudentID`) USING BTREE,
  UNIQUE KEY `student_id` (`StudentID`) USING BTREE
) ENGINE=InnoDB DEFAULT CHARSET=utf8mb4 COLLATE=utf8mb4_general_ci ROW_FORMAT=DYNAMIC;
/*!40101 SET character_set_client = @saved_cs_client */;

--
-- Table structure for table `master_cz`
--

DROP TABLE IF EXISTS `master_cz`;
/*!40101 SET @saved_cs_client     = @@character_set_client */;
/*!50503 SET character_set_client = utf8mb4 */;
CREATE TABLE `master_cz` (
  `GroupID` tinyint unsigned NOT NULL,
  `ID` bigint unsigned NOT NULL,
  `cz` tinyint unsigned NOT NULL,
  `CreateTime` datetime NOT NULL,
  `DeleteTime` datetime DEFAULT NULL,
  PRIMARY KEY (`ID`) USING BTREE
) ENGINE=InnoDB DEFAULT CHARSET=utf8mb4 COLLATE=utf8mb4_general_ci ROW_FORMAT=DYNAMIC;
/*!40101 SET character_set_client = @saved_cs_client */;

--
-- Table structure for table `ranklist`
--

DROP TABLE IF EXISTS `ranklist`;
/*!40101 SET @saved_cs_client     = @@character_set_client */;
/*!50503 SET character_set_client = utf8mb4 */;
CREATE TABLE `ranklist` (
  `GroupID` tinyint unsigned NOT NULL,
  `RankListType` int NOT NULL,
  `RankKey` bigint NOT NULL,
  `RankValue` bigint NOT NULL,
  `UpdateTime` datetime NOT NULL,
  `LastRank` int NOT NULL DEFAULT '0',
  PRIMARY KEY (`GroupID`,`RankListType`,`RankKey`) USING BTREE
) ENGINE=InnoDB DEFAULT CHARSET=utf8mb4 COLLATE=utf8mb4_general_ci ROW_FORMAT=DYNAMIC;
/*!40101 SET character_set_client = @saved_cs_client */;

--
-- Table structure for table `role`
--

DROP TABLE IF EXISTS `role`;
/*!40101 SET @saved_cs_client     = @@character_set_client */;
/*!50503 SET character_set_client = utf8mb4 */;
CREATE TABLE `role` (
  `GroupID` tinyint unsigned NOT NULL,
  `RoleID` int unsigned NOT NULL,
  `RoleName` varchar(12) CHARACTER SET utf8mb4 COLLATE utf8mb4_general_ci NOT NULL,
  `UserName` varchar(64) CHARACTER SET utf8mb4 COLLATE utf8mb4_general_ci NOT NULL,
  `CreateTime` datetime NOT NULL,
  `DeleteTime` datetime DEFAULT NULL,
  `LoginTime` datetime NOT NULL,
  `RoleDeleted` tinyint NOT NULL,
  `BaseData` blob NOT NULL,
  `RoleData` blob NOT NULL,
  PRIMARY KEY (`RoleID`) USING BTREE,
  UNIQUE KEY `RoleName` (`RoleName`) USING BTREE,
  KEY `IdxUserName` (`UserName`) USING BTREE
) ENGINE=InnoDB DEFAULT CHARSET=utf8mb4 COLLATE=utf8mb4_general_ci ROW_FORMAT=DYNAMIC;
/*!40101 SET character_set_client = @saved_cs_client */;

--
-- Table structure for table `shop_log`
--

DROP TABLE IF EXISTS `shop_log`;
/*!40101 SET @saved_cs_client     = @@character_set_client */;
/*!50503 SET character_set_client = utf8mb4 */;
CREATE TABLE `shop_log` (
  `GroupID` tinyint unsigned NOT NULL,
  `RoleID` int NOT NULL,
  `ItemTemplateID` int NOT NULL,
  `ItemCount` int NOT NULL,
  `Cost` int NOT NULL,
  `ShopTime` datetime NOT NULL,
  KEY `IDX_RoleID` (`RoleID`) USING BTREE
) ENGINE=InnoDB DEFAULT CHARSET=utf8mb4 COLLATE=utf8mb4_general_ci ROW_FORMAT=DYNAMIC;
/*!40101 SET character_set_client = @saved_cs_client */;

--
-- Table structure for table `user`
--

DROP TABLE IF EXISTS `user`;
/*!40101 SET @saved_cs_client     = @@character_set_client */;
/*!50503 SET character_set_client = utf8mb4 */;
CREATE TABLE `user` (
  `Index` int unsigned NOT NULL AUTO_INCREMENT COMMENT '序号',
  `UserName` varchar(64) CHARACTER SET utf8mb4 COLLATE utf8mb4_general_ci NOT NULL COMMENT '账号',
  `Password` varchar(64) CHARACTER SET utf8mb4 COLLATE utf8mb4_general_ci NOT NULL COMMENT '密码',
  `Question` varchar(255) CHARACTER SET utf8mb4 COLLATE utf8mb4_general_ci NOT NULL COMMENT '问题',
  `Answer` varchar(255) CHARACTER SET utf8mb4 COLLATE utf8mb4_general_ci NOT NULL COMMENT '答案',
  `QQ` varchar(255) CHARACTER SET utf8mb4 COLLATE utf8mb4_general_ci NOT NULL COMMENT 'QQ号',
  `Invite` varchar(255) CHARACTER SET utf8mb4 COLLATE utf8mb4_general_ci NOT NULL COMMENT '邀请码',
  `RegisterTime` datetime NOT NULL COMMENT '注册时间',
  `RealMoney` int NOT NULL DEFAULT '0' COMMENT '元宝数量',
  PRIMARY KEY (`Index`) USING BTREE,
  UNIQUE KEY `uq_account_username` (`UserName`),
  KEY `IdxUserName` (`UserName`) USING BTREE
) ENGINE=InnoDB DEFAULT CHARSET=utf8mb4 COLLATE=utf8mb4_general_ci ROW_FORMAT=DYNAMIC;
/*!40101 SET character_set_client = @saved_cs_client */;

--
-- Table structure for table `variable`
--

DROP TABLE IF EXISTS `variable`;
/*!40101 SET @saved_cs_client     = @@character_set_client */;
/*!50503 SET character_set_client = utf8mb4 */;
CREATE TABLE `variable` (
  `GroupID` tinyint unsigned NOT NULL,
  `VarIndex` bigint NOT NULL,
  `VarValue` int NOT NULL,
  PRIMARY KEY (`GroupID`,`VarIndex`) USING BTREE
) ENGINE=InnoDB DEFAULT CHARSET=utf8mb4 COLLATE=utf8mb4_general_ci ROW_FORMAT=DYNAMIC;
/*!40101 SET character_set_client = @saved_cs_client */;

--
-- Table structure for table `version`
--

DROP TABLE IF EXISTS `version`;
/*!40101 SET @saved_cs_client     = @@character_set_client */;
/*!50503 SET character_set_client = utf8mb4 */;
CREATE TABLE `version` (
  `id` varchar(64) CHARACTER SET utf8mb4 COLLATE utf8mb4_general_ci NOT NULL,
  `number` int NOT NULL COMMENT '正常应该写8, 卖家给的sql中log的文件执行完了是15',
  PRIMARY KEY (`id`)
) ENGINE=InnoDB DEFAULT CHARSET=utf8mb4 COLLATE=utf8mb4_general_ci ROW_FORMAT=DYNAMIC;
/*!40101 SET character_set_client = @saved_cs_client */;

--
-- Current Database: `cqyh_names`
--

CREATE DATABASE /*!32312 IF NOT EXISTS*/ `cqyh_names` /*!40100 DEFAULT CHARACTER SET utf8mb4 COLLATE utf8mb4_0900_ai_ci */ /*!80016 DEFAULT ENCRYPTION='N' */;

USE `cqyh_names`;

--
-- Table structure for table `guild`
--

DROP TABLE IF EXISTS `guild`;
/*!40101 SET @saved_cs_client     = @@character_set_client */;
/*!50503 SET character_set_client = utf8mb4 */;
CREATE TABLE `guild` (
  `GuildID` int unsigned NOT NULL AUTO_INCREMENT,
  `GuildName` varchar(25) NOT NULL,
  PRIMARY KEY (`GuildID`)
) ENGINE=InnoDB DEFAULT CHARSET=utf8mb4 COLLATE=utf8mb4_0900_ai_ci;
/*!40101 SET character_set_client = @saved_cs_client */;

--
-- Table structure for table `role`
--

DROP TABLE IF EXISTS `role`;
/*!40101 SET @saved_cs_client     = @@character_set_client */;
/*!50503 SET character_set_client = utf8mb4 */;
CREATE TABLE `role` (
  `RoleID` int unsigned NOT NULL AUTO_INCREMENT,
  `RoleName` varchar(25) NOT NULL,
  PRIMARY KEY (`RoleID`)
) ENGINE=InnoDB DEFAULT CHARSET=utf8mb4 COLLATE=utf8mb4_0900_ai_ci;
/*!40101 SET character_set_client = @saved_cs_client */;
/*!40103 SET TIME_ZONE=@OLD_TIME_ZONE */;

/*!40101 SET SQL_MODE=@OLD_SQL_MODE */;
/*!40014 SET FOREIGN_KEY_CHECKS=@OLD_FOREIGN_KEY_CHECKS */;
/*!40014 SET UNIQUE_CHECKS=@OLD_UNIQUE_CHECKS */;
/*!40101 SET CHARACTER_SET_CLIENT=@OLD_CHARACTER_SET_CLIENT */;
/*!40101 SET CHARACTER_SET_RESULTS=@OLD_CHARACTER_SET_RESULTS */;
/*!40101 SET COLLATION_CONNECTION=@OLD_COLLATION_CONNECTION */;
/*!40111 SET SQL_NOTES=@OLD_SQL_NOTES */;

-- Dump completed on 2026-12-02 15:45:57

USE cqyh_name;
INSERT INTO version(id,number) VALUES ('all',8);
