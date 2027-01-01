/*
 *MIT License
 *
 *Copyright (c) 2023 Azerothcore
 *
 *Permission is hereby granted, free of charge, to any person obtaining a copy
 *of this software and associated documentation files (the "Software"), to deal
 *in the Software without restriction, including without limitation the rights
 *to use, copy, modify, merge, publish, distribute, sublicense, and/or sell
 *copies of the Software, and to permit persons to whom the Software is
 *furnished to do so, subject to the following conditions:
 *
 *The above copyright notice and this permission notice shall be included in all
 *copies or substantial portions of the Software.
 *
 *THE SOFTWARE IS PROVIDED "AS IS", WITHOUT WARRANTY OF ANY KIND, EXPRESS OR
 *IMPLIED, INCLUDING BUT NOT LIMITED TO THE WARRANTIES OF MERCHANTABILITY,
 *FITNESS FOR A PARTICULAR PURPOSE AND NONINFRINGEMENT. IN NO EVENT SHALL THE
 *AUTHORS OR COPYRIGHT HOLDERS BE LIABLE FOR ANY CLAIM, DAMAGES OR OTHER
 *LIABILITY, WHETHER IN AN ACTION OF CONTRACT, TORT OR OTHERWISE, ARISING FROM,
 *OUT OF OR IN CONNECTION WITH THE SOFTWARE OR THE USE OR OTHER DEALINGS IN THE
 *SOFTWARE.
 */

#ifndef SC_ACMGR_H
#define SC_ACMGR_H

#include "Chat.h"
#include "Common.h"
#include "EventEmitter.h"
#include "ObjectGuid.h"
#include "ScriptMgr.h"
#include "SharedDefines.h"
#include "AnticheatData.h" // Depends on MovementInfo from core headers above via circular include
#include <array>
#include <atomic>
#include <mutex>
#include <unordered_map>
#include <vector>

class Player;
class AnticheatData;
class WorldPacket;
class WorldSession;

enum ReportTypes : uint8
{
    SPEED_HACK_REPORT = 0,
    FLY_HACK_REPORT = 1,
    WALK_WATER_HACK_REPORT = 2,
    JUMP_HACK_REPORT = 3,
    TELEPORT_PLANE_HACK_REPORT = 4,
    CLIMB_HACK_REPORT = 5,
    TELEPORT_HACK_REPORT = 6,
    IGNORE_CONTROL_REPORT = 7,
    ZAXIS_HACK_REPORT = 8,
    ANTISWIM_HACK_REPORT = 9,
    GRAVITY_HACK_REPORT = 10,
    ANTIKNOCK_BACK_HACK_REPORT = 11,
    NO_FALL_DAMAGE_HACK_REPORT = 12,
    OP_ACK_HACK_REPORT = 13,
    COUNTER_MEASURES_REPORT = 14
   // MAX_REPORT_TYPES
};

// GUID is the key.
typedef std::map<ObjectGuid, AnticheatData> AnticheatPlayersDataMap;

constexpr uint32 ACK_CHECK_INTERVAL = 4000;
constexpr std::size_t ORDER_BUCKET_COUNT = 64;
constexpr std::size_t MAX_PENDING_ORDERS_PER_PLAYER = 64;

struct PendingMoveOrder
{
    ObjectGuid MoverGuid;
    uint16 ExpectedAckOpcode;
    uint32 Counter;
    uint32 SentTime;
};

struct PlayerOrderState
{
    std::vector<PendingMoveOrder> PendingOrders;
    uint32 CheckTimer = ACK_CHECK_INTERVAL;
};

struct alignas(64) PlayerOrderBucket
{
    std::atomic<uint32> PendingCount{ 0 };
    std::mutex Mutex;
    std::unordered_map<ObjectGuid, PlayerOrderState> Players;
};

class AnticheatMgr
{
    AnticheatMgr();
    ~AnticheatMgr();

    public:
        static AnticheatMgr* instance()
        {
           static AnticheatMgr* instance = new AnticheatMgr();
           return instance;
        }

        EventEmitter<void(Player*, uint16)> OnReport;

        void DoToAllGMs(std::function<void(Player*)> exec);

        void StartHackDetection(Player* player, MovementInfo movementInfo, uint32 opcode);
        void SavePlayerData(Player* player);
        void SavePlayerDataDaily(Player* player);
        void LoadConfig();
        [[nodiscard]] bool IsOpAckTrackingEnabled() const
        {
            return _enabled.load(std::memory_order_relaxed) &&
                _opAckOrderHackEnabled.load(std::memory_order_relaxed);
        }

        void HandlePlayerLogin(Player* player);
        void HandlePlayerLogout(Player* player);
        void HandlePlayerMapChanged(Player* player);
        void AckUpdate(Player* player, uint32 diff);

        // orders
        void OrderSent(WorldSession* session, WorldPacket const& packet);
        void CheckForOrderAck(WorldSession* session, WorldPacket const& packet);
        void ClearPendingOrders(ObjectGuid guid);

        uint32 GetTotalReports(ObjectGuid guid);
        float GetAverage(ObjectGuid guid);
        uint32 GetTypeReports(ObjectGuid guid, ReportTypes type);

        [[nodiscard]] const char* GetReportNameFromReportType(ReportTypes reportType);

        void AnticheatGlobalCommand(ChatHandler* handler);
        void AnticheatDeleteCommand(ObjectGuid guid);
        void AnticheatPurgeCommand(ChatHandler* handler);
        void ResetDailyReportStates();

    private:
        void SpeedHackDetection(Player* player, MovementInfo movementInfo);
        void FlyHackDetection(Player* player, MovementInfo movementInfo);
        void JumpHackDetection(Player* player, MovementInfo movementInfo, uint32 opcode);
        void TeleportPlaneHackDetection(Player* player, MovementInfo, uint32 opcode);
        void ClimbHackDetection(Player* player, MovementInfo movementInfo, uint32 opcode);
        void TeleportHackDetection(Player* player, MovementInfo movementInfo);
        void IgnoreControlHackDetection(Player* player, MovementInfo movementInfo, uint32 opcode);
        void GravityHackDetection(Player* player, MovementInfo movementInfo);
        void WalkOnWaterHackDetection(Player* player, MovementInfo movementInfo);
        void ZAxisHackDetection(Player* player, MovementInfo movementInfo);
        void AntiSwimHackDetection(Player* player, MovementInfo movementInfo, uint32 opcode);
        void AntiKnockBackHackDetection(Player* player, MovementInfo movementInfo);
        void NoFallDamageDetection(Player* player, MovementInfo movementInfo);
        void BGreport(Player* player, MovementInfo movementInfo);
        void CheckStartPositions(Player* player, MovementInfo movementInfo);
        void BGStartExploit(Player* player, MovementInfo movementInfo);
        void BuildReport(Player* player, ReportTypes reportType, Optional<MovementInfo> optMovementInfo);
        bool MustCheckTempReports(ReportTypes type);
        void SendMiddleScreenGMMessage(std::string str);

        [[nodiscard]] uint32 GetAlertFrequencyConfigFromReportType(ReportTypes reportType);
        [[nodiscard]] uint32 GetMinimumReportInChatThresholdConfigFromReportType(ReportTypes reportType);
        [[nodiscard]] uint32 GetMaximumReportInChatThresholdConfigFromReportType(ReportTypes reportType);
        void BuildAndSendReportToIngameGameMasters(Player* player, ReportTypes reportType, Optional<MovementInfo> optMovementInfo);

        [[nodiscard]] uint32 GetTeleportSkillCooldownDurationInMS(Player* player) const;
        [[nodiscard]] float GetTeleportSkillDistanceInYards(Player* player) const;
        [[nodiscard]] float GetPlayerCurrentSpeedRate(Player* player) const;
        [[nodiscard]] bool IsPlayerExemptFromAnticheat(Player const* player) const;
        [[nodiscard]] PlayerOrderBucket& GetOrderBucket(ObjectGuid guid);
        std::array<Position, PVP_TEAMS_COUNT> _startPosition;
        Position const* GetTeamStartPosition(TeamId teamId) const;
        AnticheatPlayersDataMap m_Players;                        ///< Player data
        std::array<PlayerOrderBucket, ORDER_BUCKET_COUNT> _orderBuckets;
        std::atomic<bool> _enabled{ true };
        std::atomic<bool> _opAckOrderHackEnabled{ true };
        std::atomic<bool> _enabledOnGmAccounts{ false };
        std::atomic<bool> _writeLog{ true };
};

#define sAnticheatMgr AnticheatMgr::instance()

#endif
