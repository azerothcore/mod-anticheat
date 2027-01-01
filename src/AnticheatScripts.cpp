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

#include "Config.h"
#include "AnticheatMgr.h"
#include "Object.h"
#include "AccountMgr.h"
#include "Chat.h"
#include "Player.h"
#include "Timer.h"
#include "GameTime.h"
#include "WorldSessionMgr.h"
#include "AllGameObjectScript.h"
#include "AllSpellScript.h"
#include "Opcodes.h"
#include "ServerScript.h"
#include "SharedDefines.h"
#include "SpellInfo.h"
#include "WorldPacket.h"

Seconds resetTime = 0s;
Seconds lastIterationPlayer = GameTime::GetUptime() + 30s; //TODO: change 30 secs static to a configurable option

class AnticheatPlayerScript : public PlayerScript
{
public:
    AnticheatPlayerScript() : PlayerScript("AnticheatPlayerScript",
    {
        PLAYERHOOK_ON_LOGOUT,
        PLAYERHOOK_ON_LOGIN,
        PLAYERHOOK_ON_UPDATE,
        PLAYERHOOK_ON_MAP_CHANGED,
        PLAYERHOOK_ON_BEFORE_TELEPORT
    }) { }

    void OnPlayerLogout(Player* player) override
    {
        sAnticheatMgr->HandlePlayerLogout(player);
    }

    void OnPlayerLogin(Player* player) override
    {
        sAnticheatMgr->HandlePlayerLogin(player);

        if (sConfigMgr->GetOption<bool>("Anticheat.LoginMessage", true))
            ChatHandler(player->GetSession()).PSendSysMessage("This server is running an Anticheat Module.");
    }

    void OnPlayerUpdate(Player* player, uint32 diff) override
    {
        if (sConfigMgr->GetOption<bool>("Anticheat.OpAckOrderHack", true) && sConfigMgr->GetOption<bool>("Anticheat.Enabled", true))
            sAnticheatMgr->AckUpdate(player, diff);

        if (sAnticheatMgr->IsDoorHackEnabled())
            sAnticheatMgr->DropUnseenDoors(player);
    }

    void OnPlayerMapChanged(Player* player) override
    {
        sAnticheatMgr->OnPlayerTeleportOrMapChange(player);
    }

    bool OnPlayerBeforeTeleport(Player* player, uint32 /*mapid*/, float /*x*/, float /*y*/, float /*z*/,
        float /*orientation*/, uint32 /*options*/, Unit* /*target*/) override
    {
        sAnticheatMgr->OnPlayerTeleportOrMapChange(player);
        return true;
    }
};

class AnticheatWorldScript : public WorldScript
{
public:
    AnticheatWorldScript() : WorldScript("AnticheatWorldScript", { WORLDHOOK_ON_UPDATE, WORLDHOOK_ON_AFTER_CONFIG_LOAD }) { }

    void OnUpdate(uint32 /* diff */) override // unusued parameter
    {
        if (GameTime::GetGameTime() > resetTime)
        {
            LOG_INFO("module", "Anticheat: Resetting daily report states.");
            sAnticheatMgr->ResetDailyReportStates();
            UpdateReportResetTime();
            LOG_INFO("module", "Anticheat: Next daily report reset: {}", Acore::Time::TimeToHumanReadable(resetTime));
        }

        if (GameTime::GetUptime() > lastIterationPlayer)
        {
            lastIterationPlayer = GameTime::GetUptime() + Seconds(sConfigMgr->GetOption<uint32>("Anticheat.SaveReportsTime", 60));

            LOG_INFO("module", "Saving reports for {} players.", sWorldSessionMgr->GetPlayerCount());

            WorldSessionMgr::SessionMap const& sessionMap = sWorldSessionMgr->GetAllSessions();
            for (WorldSessionMgr::SessionMap::const_iterator itr = sessionMap.begin(); itr != sessionMap.end(); ++itr)
                if (Player* plr = itr->second->GetPlayer())
                    sAnticheatMgr->SavePlayerData(plr);
        }
    }

    void OnAfterConfigLoad(bool /* reload */) override // unusued parameter
    {
        sAnticheatMgr->OnConfigLoad();
        LOG_INFO("module", "AnticheatModule Loaded.");
    }

    void UpdateReportResetTime()
    {
        resetTime = Seconds(Acore::Time::GetNextTimeWithDayAndHour(-1, 6));
    }
};

class AnticheatMovementHandlerScript : public MovementHandlerScript
{
public:
    AnticheatMovementHandlerScript() : MovementHandlerScript("AnticheatMovementHandlerScript", { MOVEMENTHOOK_ON_PLAYER_MOVE }) { }

    void OnPlayerMove(Player* player, MovementInfo mi, uint32 opcode) override
    {
        if (!player->GetSession()->IsGMAccount() || sConfigMgr->GetOption<bool>("Anticheat.EnabledOnGmAccounts", false))
            sAnticheatMgr->StartHackDetection(player, mi, opcode);
    }
};

class AnticheatAllGameObjectScript : public AllGameObjectScript
{
public:
    AnticheatAllGameObjectScript() : AllGameObjectScript("AnticheatAllGameObjectScript") { }

    void OnGameObjectAddWorld(GameObject* go) override
    {
        sAnticheatMgr->OnDoorEvent(go, true);
    }

    void OnGameObjectStateChanged(GameObject* go, uint32 state) override
    {
        sAnticheatMgr->OnDoorEvent(go, state != GO_STATE_READY);
    }

    void OnGameObjectLootStateChanged(GameObject* go, uint32 /*state*/, Unit* /*unit*/) override
    {
        sAnticheatMgr->OnDoorEvent(go, false);
    }

    void OnGameObjectRemoveWorld(GameObject* go) override
    {
        sAnticheatMgr->OnGameObjectRemoved(go);
    }
};

class AnticheatAllSpellScript : public AllSpellScript
{
public:
    AnticheatAllSpellScript() : AllSpellScript("AnticheatAllSpellScript", { ALLSPELLHOOK_ON_CAST }) { }

    void OnSpellCast(Spell* spell, Unit* /*caster*/, SpellInfo const* spellInfo, bool /*skipCheck*/) override
    {
        if (!sAnticheatMgr->IsDoorHackEnabled() || !spell || !spellInfo ||
            !spellInfo->HasEffect(SPELL_EFFECT_OPEN_LOCK))
            return;

        sAnticheatMgr->OnOpenLockSpellCast(spell);
    }
};

class AnticheatServerScript : public ServerScript
{
public:
    AnticheatServerScript() : ServerScript("AnticheatServerScript", { SERVERHOOK_ON_PACKET_SENT }) { }

    void OnPacketSent(WorldSession* session, WorldPacket const& packet) override
    {
        if (!sAnticheatMgr->IsDoorHackEnabled())
            return;

        uint16 const opcode = packet.GetOpcode();
        // The camera can go away and come back before the next update of the player
        if (opcode == SMSG_TRIGGER_CINEMATIC && session)
            sAnticheatMgr->OnPlayerTeleportOrMapChange(session->GetPlayer());

        if (opcode != SMSG_GAMEOBJECT_CUSTOM_ANIM && opcode != SMSG_GAMEOBJECT_DESPAWN_ANIM)
            return;

        if (!session || packet.size() < sizeof(uint64))
            return;

        sAnticheatMgr->OnDoorPacketSent(session, ObjectGuid(packet.read<uint64>(0)));
    }
};

void startAnticheatScripts()
{
    new AnticheatWorldScript();
    new AnticheatPlayerScript();
    new AnticheatMovementHandlerScript();
    new AnticheatAllGameObjectScript();
    new AnticheatAllSpellScript();
    new AnticheatServerScript();
}
