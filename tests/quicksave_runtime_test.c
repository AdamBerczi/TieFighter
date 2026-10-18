/* Production quicksave service and checkpoint codec with a headless host.
 * CTest writes and resumes in separate OS processes to exercise disk persistence. */
#include <assert.h>
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "tie/tie.h"
#include "tie/fediskio.h"
#include "tie/fsfx.h"
#include "tie/laser.h"
#include "tie/math2.h"
#include "tie/msg.h"
#include "tie/msgroom.h"
#include "tie/panel.h"
#include "tie/replayio.h"
#include "tie_runtime/runtime/quicksave.h"
#include "tie_runtime/runtime/mainmenu_task.h"
#include "tie_runtime/runtime/flight_screen.h"
#include "tie_runtime/runtime/profile.h"
#include "tie_runtime/timing/flight_timing_state.h"
#include "tie_runtime/timing/flight_timing.h"
#include "tie_runtime/storage/storage.h"
#include "aeron/log.h"
#include <landru/memhdl.h>

FlightObject objects[NUM_OBJECTS];
StaticObject staticobjects[NUM_STATIC_OBJECTS];
CraftData crafts[NUM_CRAFTS];
WarheadRecord warheads[NUM_WARHEAD_SLOTS];
MissionClock date, timeleft;
MissionFile mission_file_header;
RUNTIME_MissionState mission;
PlayerInFlightState pstate;
PilotRecord pilot_record;
EFGStruct fg_array[48];
FGStatus fgstatus[48];
uint8_t radiomsg[1440];
EMissionGoal cut[4];
Camera camera;
int16_t math2_randomseed, replayviewmode, inputkey, inputdeltax, inputdeltay, inputdeltaroll, inputbuttons;
uint32_t inputthrottle;
uint8_t currentbattle, currentmission, voice_id_a, voice_id_b, messagecnt, calcframerate;
uint16_t framerate, frameticks, tickcounter, maingameflag, fullupdateflag, replayavailable, replaybuffercnt;
int32_t replaytotalcnt;
int16_t lastpilotpaneldraw;
int16_t recordingreplay;
uint8_t hyperspaceflag;
void *replayptr, *replaybufferstart;
char missionfilename[64], pilotname[TIE_PILOT_FILENAME_CAPACITY];
uint8_t TieReplayMissionHeaderImage[456];
MsgHistoryEntry messagequeue[MSG_QUEUE_SLOTS];
static MsgHistoryEntry stale_history[MSG_HISTORY_SLOTS];
MsgHistoryEntry* messagehistory;
uint16_t messageloghandle;
void* savearrayptrs[68];
uint32_t savearraysizes[68];
static bool menu, paused, fail_write, fail_timing;
static TieFlightScreen screen = TIE_FLIGHT_SCREEN_NORMAL;
static int next_scene;
static char selected_pilot[17] = "TestPilot";
static char mission_name[14] = "test";
static TieFlightProfile profile = { .version = TIE_GAME_VERSION_TIE98 };
static TieFlightTimingCheckpoint cadence = { .requested_rate = 0, .step_ticks = 7, .compatibility_ticks = 7 };
static uint8_t timing_blocks[7][24];
static unsigned asset_invalidations;

static void FilePath(char* out, size_t cap, TieFileRoot root, const char* path) {
	snprintf(out, cap, "%s-%s",
			 root == TIE_FILE_ROOT_USER   ? "user"
			 : root == TIE_FILE_ROOT_TEMP ? "temp"
										  : "asset",
			 path);
	for (char* ch = out; *ch; ++ch)
		if (*ch == '/')
			*ch = '_';
}
TieFile* TieStorage_Open(TieFileRoot root, const char* path, const char* mode) {
	char file[128];
	FilePath(file, sizeof file, root, path);
	return fopen(file, mode);
}
size_t TieStorage_Read(void* p, size_t n, size_t count, TieFile* f) { return fread(p, n, count, f); }
size_t TieStorage_Write(const void* p, size_t n, size_t count, TieFile* f) { return fwrite(p, n, count, f); }
int TieStorage_Close(TieFile* f) { return fclose(f); }
int32_t TieStorage_FileLength(TieFile* f) {
	long at = ftell(f);
	fseek(f, 0, SEEK_END);
	long len = ftell(f);
	fseek(f, at, SEEK_SET);
	return (int32_t)len;
}
int TieStorage_Remove(TieFileRoot root, const char* path) {
	char file[128];
	FilePath(file, sizeof file, root, path);
	return remove(file);
}
int TieStorage_WriteAllAtomic(TieFileRoot root, const char* path, const void* p, size_t size) {
	if (fail_write)
		return -1;
	TieFile* f = TieStorage_Open(root, path, "wb");
	if (!f)
		return -1;
	bool ok = fwrite(p, 1, size, f) == size;
	return fclose(f) == 0 && ok ? 0 : -1;
}
void Aeron_LogInfo(const char* tag, const char* fmt, ...) {
	(void)tag;
	va_list args;
	va_start(args, fmt);
	vprintf(fmt, args);
	puts("");
	va_end(args);
}
bool TieMainMenu_Active(void) { return menu; }
bool TieFlightPause_IsActive(void) { return paused; }
TieFlightScreen TieFlightScreen_Active(void) { return screen; }
bool TieClassicDisplay_UsesDx5(void) { return false; }
void FlightSurface_Lock(void) { abort(); }
void FlightSurface_Unlock(void) { abort(); }
void msg_movecurrentmessageinqueue(void) {}
void msg_messagedisplay(void) {}
void TieInput_BlockKeyboard(void) {}
void TieInput_ResetThrottle(void) {}
void TieInput_ClearKeys(void) {}
void TieMouseFlight_Reset(void) {}
void TieFlightClock_Rebase(void) {}
void TieRecoveredData_AdvanceMissionLoadGeneration(void) { ++asset_invalidations; }
void xerror_Set_Landru_Exit(int16_t scene) { next_scene = scene; }
TieFrontendProfileId TieProfile_FrontendId(void) { return TIE_GAME_VERSION_TIE98; }
const TieFlightProfile* TieProfile_Flight(void) { return &profile; }
void shipext_Get_Pilot_Name(char* out, size_t size) { snprintf(out, size, "%s", selected_pilot); }
void shipext_Set_Pilot_Name(const char* name) { snprintf(selected_pilot, sizeof selected_pilot, "%s", name); }
bool shipext_Load_Pilot(const char* name) { return !strcmp(name, "TestPilot"); }
const char* shipext_Get_Mission_Name(void) { return mission_name; }
void shipext_Set_Mission_Name(const char* name) { snprintf(mission_name, sizeof mission_name, "%s", name); }
int16_t shipext_Get_Mission_Ship(void) { return 0; }
int16_t shipext_Is_Mission_Launch(void) { return 0; }
int16_t shipext_Get_Mission_Officer(void) { return 0; }
void shipext_Set_Mission_Ship(int16_t n) { (void)n; }
void shipext_Set_Mission_Launch(int16_t n) { (void)n; }
void shipext_Set_Mission_Officer(int16_t n) { (void)n; }
void TieFlightTiming_Save(TieFlightTimingCheckpoint* out) { *out = cadence; }
bool TieFlightTiming_Restore(const TieFlightTimingCheckpoint* in) {
	if (fail_timing)
		return false;
	cadence = *in;
	return true;
}
size_t TieFlightTimingState_BlockSize(TieFlightTimingBlock b) {
	(void)b;
	return 24;
}
void TieFlightTimingState_SaveBlock(TieFlightTimingBlock b, void* p) { memcpy(p, timing_blocks[b], 24); }
bool TieFlightTimingState_RestoreBlock(TieFlightTimingBlock b, const void* p, size_t size) {
	assert(size == 24);
	memcpy(timing_blocks[b], p, size);
	return true;
}
size_t TieAiLead_CheckpointSize(void) { return 24; }
void TieAiLead_SaveCheckpoint(void* p) { memcpy(p, timing_blocks[5], 24); }
bool TieAiLead_RestoreCheckpoint(const void* p, size_t size) {
	assert(size == 24);
	memcpy(timing_blocks[5], p, size);
	return true;
}
size_t TieChaseCamera_CheckpointSize(void) { return 24; }
void TieChaseCamera_SaveCheckpoint(void* p) { memcpy(p, timing_blocks[6], 24); }
bool TieChaseCamera_RestoreCheckpoint(const void* p, size_t size) {
	assert(size == 24);
	memcpy(timing_blocks[6], p, size);
	return true;
}

static void Init(void) {
	messageloghandle = xmemhdl_Alloc_Clear_Handle(32000, LANDRU_MEMORY_DEFAULT);
	assert(messageloghandle);
	void* ptrs[] = { objects,  staticobjects, crafts, warheads, &date, &timeleft, TieReplayMissionHeaderImage,
					 &mission, &pstate };
	const uint32_t sizes[] = { sizeof objects,
							   sizeof staticobjects,
							   sizeof crafts,
							   sizeof warheads,
							   sizeof date,
							   sizeof timeleft,
							   sizeof TieReplayMissionHeaderImage,
							   sizeof mission,
							   sizeof pstate };
	memcpy(savearrayptrs, ptrs, sizeof ptrs);
	memcpy(savearraysizes, sizes, sizeof sizes);
	snprintf(missionfilename, sizeof missionfilename, "mission/test.tie");
	pstate.object_idx = 3;
	pstate.player_fg_idx = 0;
	pstate.player_spec_num = 1;
	pstate.player = &objects[3];
	pstate.player_craft = &crafts[3];
	objects[3].ship_idx = 1;
	objects[3].craft_ptr = &crafts[3];
	crafts[3].status_flags = 0x20;
	mission_file_header.num_fg = 1;
	TieQuicksave_SetMissionScene(SCENE_FLIGHT_COMBAT);
	FILE* asset = fopen("asset-mission_test.tie", "wb");
	assert(asset);
	fputs("fixture mission", asset);
	fclose(asset);
}

static void ExpectRestored(void) {
	/* Uploaded scene meshes must survive restoring flight state. Their CPU
	 * upload data has already been released by normal asset preparation. */
	assert(asset_invalidations == 0);
	assert(objects[3].world_x == 123456 && crafts[3].throttle_speed == 23456);
	assert(crafts[3].hull_damage == 123 && crafts[3].current_order == 7);
	assert(mission.mission_score == 9876 && date.second == 17 && math2_randomseed == 5432);
	assert(pstate.player == &objects[3] && pstate.player_craft == &crafts[3]);
	assert(objects[3].craft_ptr == &crafts[3] && timing_blocks[2][3] == 77);
	assert(recordingreplay == 0 && replayavailable == 0 && inputthrottle == UINT32_MAX);
	assert(messagehistory == xmemhdl_Lock_Handle(messageloghandle));
	assert(!strcmp(messagehistory[0].body, "Saved history"));
}

int main(int argc, char** argv) {
	assert(argc == 2);
	Init();
	const bool restart_test = !strcmp(argv[1], "restart");
	if (!strcmp(argv[1], "write") || restart_test) {
		maingameflag = 1;
		objects[3].world_x = 123456;
		crafts[3].throttle_speed = 23456;
		crafts[3].hull_damage = 123;
		crafts[3].current_order = 7;
		mission.mission_score = 9876;
		date.second = 17;
		math2_randomseed = 5432;
		timing_blocks[2][3] = 77;
		MsgHistoryEntry* live_history = xmemhdl_Lock_Handle(messageloghandle);
		snprintf(live_history[0].body, sizeof live_history[0].body, "Saved history");
		/* No radio/event has populated the cached global alias yet. */
		messagehistory = restart_test ? live_history : NULL;
		TieQuicksave_Request(false);
		assert(!TieQuicksave_Service());
		assert(strstr(TieQuicksave_ConsumeStatus(), "saved"));
		objects[3].world_x = 10;
		fail_write = true;
		TieQuicksave_Request(false);
		assert(!TieQuicksave_Service());
		assert(strstr(TieQuicksave_ConsumeStatus(), "failed"));
		fail_write = false;
		/* Restart the same mission: the old alias can now address unrelated
		 * storage. Loading must only write the new mission's history handle. */
		xmemhdl_Free_Handle(messageloghandle);
		messageloghandle = xmemhdl_Alloc_Clear_Handle(32000, LANDRU_MEMORY_DEFAULT);
		assert(messageloghandle);
		memset(stale_history, 0xa5, sizeof stale_history);
		messagehistory = stale_history;
		TieQuicksave_Request(true);
		assert(TieQuicksave_Service());
		ExpectRestored();
		for (size_t i = 0; i < sizeof stale_history; ++i)
			assert(((unsigned char*)stale_history)[i] == 0xa5);
		/* A rejected save must not replace the persistent slot. */
		objects[3].world_x = 42;
		for (int boundary = 0; boundary < 5; ++boundary) {
			paused = boundary == 0;
			screen = boundary == 1 ? TIE_FLIGHT_SCREEN_MAP : TIE_FLIGHT_SCREEN_NORMAL;
			hyperspaceflag = boundary == 2;
			replayviewmode = boundary == 3;
			maingameflag = boundary != 4;
			TieQuicksave_Request(false);
			assert(!TieQuicksave_Service());
			assert(strstr(TieQuicksave_ConsumeStatus(), "available"));
			TieQuicksave_Request(true);
			assert(!TieQuicksave_Service());
			assert(objects[3].world_x == 42);
		}
		paused = false;
		screen = TIE_FLIGHT_SCREEN_NORMAL;
		hyperspaceflag = replayviewmode = 0;
		maingameflag = 1;
		TieQuicksave_Request(true);
		assert(TieQuicksave_Service());
		ExpectRestored();
	} else {
		menu = true;
		maingameflag = 0;
		assert(objects[3].world_x == 0);
		TieQuicksave_Request(true);
		assert(!TieQuicksave_Service());
		assert(TieQuicksave_ResumePending() && next_scene == SCENE_FLIGHT_COMBAT);
		TieQuicksave_PrepareMission();
		menu = false;
		maingameflag = 1;
		assert(TieQuicksave_RestorePending());
		ExpectRestored();
		objects[3].world_x = 42;
		/* Missing/undersized live history must fail before mutating state. */
		LandruHandle live_handle = messageloghandle;
		messageloghandle = LANDRU_NULL_HANDLE;
		messagehistory = NULL;
		TieQuicksave_Request(true);
		assert(!TieQuicksave_Service());
		assert(objects[3].world_x == 42 && messagehistory == NULL);
		messageloghandle = xmemhdl_Alloc_Handle(16, LANDRU_MEMORY_DEFAULT);
		assert(messageloghandle);
		TieQuicksave_Request(true);
		assert(!TieQuicksave_Service());
		assert(objects[3].world_x == 42 && messagehistory == NULL);
		xmemhdl_Free_Handle(messageloghandle);
		messageloghandle = live_handle;
		fail_timing = true;
		TieQuicksave_Request(true);
		assert(!TieQuicksave_Service());
		assert(objects[3].world_x == 42);
		fail_timing = false;
		profile.model_source = TIE_FLIGHT_MODEL_SOURCE_REMASTERED;
		TieQuicksave_Request(true);
		assert(!TieQuicksave_Service());
		assert(objects[3].world_x == 42);
		profile.model_source = 0;
		FILE* file = fopen("user-quicksave.otq", "r+b");
		assert(file);
		int first = fgetc(file);
		rewind(file);
		fputc(first ^ 1, file);
		fclose(file);
		TieQuicksave_Request(true);
		assert(!TieQuicksave_Service());
		assert(objects[3].world_x == 42);
		file = fopen("user-quicksave.otq", "r+b");
		assert(file);
		fputc(first, file);
		fclose(file);
		replayviewmode = 1;
		TieQuicksave_Request(true);
		assert(!TieQuicksave_Service());
		assert(objects[3].world_x == 42);
	}
	TieQuicksave_Shutdown();
	xmem_Close_Memory();
	puts("PASS: mission quicksave checkpoint and separate-process resume");
}
