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

#ifndef SC_ACDATA_H
#define SC_ACDATA_H

#include "AnticheatMgr.h"
#include "Duration.h"
#include "ObjectGuid.h"
#include "Position.h"
#include <atomic>
#include <cstddef>
#include <vector>

#define MAX_REPORT_TYPES 16

class WorldSession;

class AnticheatData
{
public:
    static constexpr std::size_t MAX_SEEN_DOORS = 16;

    struct DoorSnapshot
    {
        uint32 phaseMask;
        uint32 flags;
        float x;
        float y;
        float z;
        float o;

        bool operator==(DoorSnapshot const& other) const = default;
    };

    struct SeenDoor
    {
        ObjectGuid guid;
        DoorSnapshot snapshot;
        Milliseconds firstSeenTime;
        Milliseconds firstSeenRunTime;
    };

    AnticheatData();
    ~AnticheatData();

    void SetLastInformations(MovementInfo movementInfo, uint32 opcode, uint32 mapId, float speedRate);

    void SetLastOpcode(uint32 opcode);
    uint32 GetLastOpcode() const;

    const MovementInfo& GetLastMovementInfo() const;
    void SetLastMovementInfo(MovementInfo& moveInfo);

    [[nodiscard]] uint32 GetLastMapId() const { return lastMapId; }
    void SetLastMapId(float mapId) { lastMapId = mapId; }

    [[nodiscard]] float GetLastSpeedRate() const { return lastSpeedRate; }
    void SetLastSpeedRate(float speedRate) { lastSpeedRate = speedRate; }

    void SetPosition(float x, float y, float z, float o, uint32 mapId);

    uint32 GetTotalReports() const;
    void SetTotalReports(uint32 _totalReports);

    uint32 GetTypeReports(uint8 type) const;
    void SetTypeReports(uint8 type, uint32 amount);

    float GetAverage() const;
    void SetAverage(float _average);

    uint32 GetCreationTime() const;
    void SetCreationTime(uint32 creationTime);

    void SetTempReports(uint32 amount, uint8 type);
    uint32 GetTempReports(uint8 type);

    void SetTempReportsTimer(uint32 time, uint8 type);
    uint32 GetTempReportsTimer(uint8 type);

    void SetDailyReportState(bool b);
    bool GetDailyReportState();

    [[nodiscard]] bool GetJustUsedMovementSpell() const { return justUsedMovementSpell; }
    void SetJustUsedMovementSpell(bool value) { justUsedMovementSpell = value; }

    [[nodiscard]] uint32 GetLastPhaseMask() const { return lastPhaseMask; }
    void SetLastPhaseMask(uint32 phaseMask) { lastPhaseMask = phaseMask; }

    [[nodiscard]] Milliseconds GetLastMoveServerTime() const { return lastMoveServerTime; }
    void SetLastMoveServerTime(Milliseconds time) { lastMoveServerTime = time; }

    [[nodiscard]] Milliseconds GetLastLagTime() const { return lastLagTime; }
    void SetLastLagTime(Milliseconds time) { lastLagTime = time; }

    [[nodiscard]] WorldSession const* GetLastSession() const { return lastSession; }
    void SetLastSession(WorldSession const* session) { lastSession = session; }

    [[nodiscard]] uint32 GetLastInstanceId() const { return lastInstanceId; }
    void SetLastInstanceId(uint32 instanceId) { lastInstanceId = instanceId; }

    [[nodiscard]] Milliseconds GetLastDoorRefreshTime() const { return lastDoorRefreshTime; }
    void SetLastDoorRefreshTime(Milliseconds time) { lastDoorRefreshTime = time; }

    [[nodiscard]] int64 GetDoorEnabledTimeMs() const { return doorEnabledTimeMs; }
    void SetDoorEnabledTimeMs(int64 enabledTimeMs) { doorEnabledTimeMs = enabledTimeMs; }

    [[nodiscard]] Milliseconds GetClientRunTime() const { return clientRunTime; }
    void AddClientRunTime(Milliseconds diff) { clientRunTime += diff; }

    void MarkDoorResetPending() { doorResetPending.store(true, std::memory_order_release); }
    [[nodiscard]] bool ConsumeDoorResetPending()
    {
        return doorResetPending.load(std::memory_order_acquire) &&
            doorResetPending.exchange(false, std::memory_order_acq_rel);
    }

    [[nodiscard]] std::vector<SeenDoor>& GetSeenDoors() { return seenDoors; }
    void ClearSeenDoors() { seenDoors.clear(); lastDoorRefreshTime = 0ms; }

    [[nodiscard]] Position const& GetDoorAnchorPos() const { return doorAnchorPos; }
    [[nodiscard]] uint32 GetDoorAnchorDirFlags() const { return doorAnchorDirFlags; }
    [[nodiscard]] bool HasDoorAnchor() const { return hasDoorAnchor; }
    void SetDoorAnchor(Position const& pos, uint32 dirFlags)
    {
        doorAnchorPos = pos;
        doorAnchorDirFlags = dirFlags;
        hasDoorAnchor = true;
    }
    void ResetDoorState()
    {
        ClearSeenDoors();
        hasDoorAnchor = false;
        inKnockback = false;
    }

    [[nodiscard]] bool IsInKnockback() const { return inKnockback; }
    void SetInKnockback(bool value) { inKnockback = value; }
private:
    uint32 lastOpcode;
    MovementInfo lastMovementInfo;
    uint32 lastMapId;
    float lastSpeedRate;
    uint32 totalReports;
    uint32 typeReports[MAX_REPORT_TYPES];
    float average;
    uint32 creationTime;
    uint32 tempReports[MAX_REPORT_TYPES];
    uint32 tempReportsTimer[MAX_REPORT_TYPES];
    bool hasDailyReport;
    bool justUsedMovementSpell;
    uint32 lastPhaseMask;
    Milliseconds lastMoveServerTime;
    Milliseconds lastLagTime;
    WorldSession const* lastSession;
    uint32 lastInstanceId;
    Milliseconds lastDoorRefreshTime;
    Milliseconds clientRunTime;
    int64 doorEnabledTimeMs;
    std::vector<SeenDoor> seenDoors;
    Position doorAnchorPos;
    uint32 doorAnchorDirFlags;
    bool hasDoorAnchor;
    bool inKnockback;
    std::atomic<bool> doorResetPending;
};

#endif
