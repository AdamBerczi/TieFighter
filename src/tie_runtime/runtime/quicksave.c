#include "tie_runtime/runtime/quicksave.h"

#include "tie/tie.h"
#include "tie/feinput.h"
#include "tie/fediskio.h"
#include "tie/fsfx.h"
#include "tie/math2.h"
#include "tie/msg.h"
#include "tie/msgroom.h"
#include "tie/panelrts.h"
#include "tie/replayio.h"
#include "tie/shipext.h"
#include "tie_runtime/display/classic_display.h"
#include "tie/flight_surface_tie98.h"
#include "tie_runtime/input/input.h"
#include "tie_runtime/input/keyboard_mapping.h"
#include "tie_runtime/input/mouse_flight.h"
#include "tie_runtime/runtime/flight_requests.h"
#include "tie_runtime/runtime/flight_screen.h"
#include "tie_runtime/runtime/mainmenu_task.h"
#include "tie_runtime/runtime/profile.h"
#include "tie_runtime/runtime/replay_format.h"
#include "tie_runtime/storage/mission_records.h"
#include "tie_runtime/storage/quicksave_file.h"
#include "tie_runtime/storage/storage.h"
#include "tie_runtime/timing/flight_checkpoint.h"
#include "tie_runtime/timing/flight_clock.h"
#include "aeron/log.h"
#include <landru/error.h>
#include <landru/memhdl.h>
#include <stddef.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#ifndef TIE_VERSION_STRING
#define TIE_VERSION_STRING "development"
#endif

#define SAVE_FILE "quicksave.otq"
#define TIMING_FILE "quicksave-timing.tmp"

typedef struct SaveContext {
	char mission_path[64];
	char pilot[17];
	char mission_name[14];
	uint32_t mission_hash;
	PilotRecord pilot_record;
	int16_t scene, ship, launch, officer;
	uint8_t train_craft, train_level, mission_mode, difficulty;
	uint8_t battle, mission_index, voice_a, voice_b;
} SaveContext;

typedef struct SaveRegion {
	void* data;
	size_t size;
} SaveRegion;
#define REGION(value) { &(value), sizeof(value) }

static int mission_scene;
static int request;
static uint8_t* resume_payload;
static char status[160];
static bool status_pending;

static size_t ExtraRegions(SaveRegion* out, MsgHistoryEntry* history) {
	const SaveRegion regions[] = {
		REGION(fg_array),
		REGION(radiomsg),
		REGION(cut),
		REGION(fgstatus),
		REGION(camera),
		REGION(math2_randomseed),
		REGION(currentbattle),
		REGION(currentmission),
		REGION(voice_id_a),
		REGION(voice_id_b),
		REGION(messagequeue),
		REGION(messagecnt),
		REGION(framerate),
		REGION(frameticks),
		{ history, MSG_HISTORY_SLOTS * sizeof(MsgHistoryEntry) },
	};
	memcpy(out, regions, sizeof regions);
	return sizeof regions / sizeof regions[0];
}

static MsgHistoryEntry* LockHistory(void) {
	/* The cached messagehistory alias is only refreshed when a radio/event
	 * message is logged. A new mission may have freed its old allocation. */
	if (xmemhdl_Get_Handle_Size(messageloghandle) < MSG_HISTORY_SLOTS * sizeof(MsgHistoryEntry))
		return NULL;
	return xmemhdl_Lock_Handle(messageloghandle);
}

static size_t CoreSize(void) {
	size_t size = 0;
	for (size_t i = 0; savearrayptrs[i]; ++i)
		size += savearraysizes[i];
	SaveRegion extra[32];
	const size_t count = ExtraRegions(extra, NULL);
	for (size_t i = 0; i < count; ++i)
		size += extra[i].size;
	return size;
}

static size_t PayloadSize(void) { return sizeof(SaveContext) + CoreSize() + TieFlightCheckpoint_Size(); }

static uint32_t Layout(void) {
	uint32_t sizes[104] = { 0x12345678, 1, sizeof(void*), sizeof(SaveContext) };
	size_t n = 4;
	for (size_t i = 0; savearrayptrs[i]; ++i)
		sizes[n++] = savearraysizes[i];
	SaveRegion extra[32];
	const size_t count = ExtraRegions(extra, NULL);
	for (size_t i = 0; i < count; ++i)
		sizes[n++] = (uint32_t)extra[i].size;
	sizes[n++] = (uint32_t)TieFlightCheckpoint_Size();
	sizes[n++] = TieProfile_FrontendId();
	sizes[n++] = TieProfile_Flight()->version;
	sizes[n++] = TieProfile_Flight()->model_source;
	sizes[n++] = TieProfile_Flight()->tie98_original_renderer;
	sizes[n++] = TieProfile_Flight()->update_rate;
	sizes[n++] = TieQuicksave_Hash(TIE_VERSION_STRING, strlen(TIE_VERSION_STRING));
	return TieQuicksave_Hash(sizes, n * sizeof *sizes);
}

static void Notify(const char* text) {
	snprintf(status, sizeof status, "%s", text);
	status_pending = true;
	Aeron_LogInfo("tie.quicksave", "%s", text);
	if (!maingameflag || replayviewmode || TieFlightScreen_Active() != TIE_FLIGHT_SCREEN_NORMAL)
		return;
	/* Use the existing transient HUD message band, with no voice/history entry. */
	if (TieClassicDisplay_UsesDx5())
		FlightSurface_Lock();
	msg_movecurrentmessageinqueue();
	memset(&messagequeue[0], 0, sizeof messagequeue[0]);
	messagequeue[0].template_idx = 0;
	messagequeue[0].msg_type = 3;
	snprintf(messagequeue[0].body, sizeof messagequeue[0].body, "%.69s", text);
	msg_messagedisplay();
	if (TieClassicDisplay_UsesDx5())
		FlightSurface_Unlock();
}

const char* TieQuicksave_ConsumeStatus(void) {
	if (!status_pending)
		return NULL;
	status_pending = false;
	return status;
}

static uint8_t* ReadAll(TieFileRoot root, const char* path, size_t* length) {
	TieFile* file = TieStorage_Open(root, path, "rb");
	if (!file)
		return NULL;
	const int32_t size = TieStorage_FileLength(file);
	uint8_t* bytes = size > 0 && size <= TIE_QUICKSAVE_MAX_SIZE ? malloc((size_t)size) : NULL;
	const bool ok = bytes && TieStorage_Read(bytes, 1, (size_t)size, file) == (size_t)size;
	const bool closed = TieStorage_Close(file) == 0;
	if (!ok || !closed) {
		free(bytes);
		return NULL;
	}
	*length = (size_t)size;
	return bytes;
}

static bool MissionHash(const char* path, uint32_t* hash) {
	size_t size;
	uint8_t* bytes = ReadAll(TIE_FILE_ROOT_FLIGHT_ASSET, path, &size);
	if (!bytes)
		return false;
	*hash = TieQuicksave_Hash(bytes, size);
	free(bytes);
	return true;
}

static size_t SlotOffset(size_t slot) {
	size_t offset = sizeof(SaveContext);
	for (size_t i = 0; i < slot; ++i)
		offset += savearraysizes[i];
	return offset;
}

static bool Validate(const uint8_t* bytes) {
	SaveContext context;
	memcpy(&context, bytes, sizeof context);
	if (!memchr(context.mission_path, 0, sizeof context.mission_path) ||
		!memchr(context.pilot, 0, sizeof context.pilot) || !context.pilot[0] ||
		!memchr(context.mission_name, 0, sizeof context.mission_name) ||
		strncmp(context.mission_path, "mission/", 8) || strstr(context.mission_path, "..") ||
		strchr(context.mission_path, '\\') || strchr(context.mission_path, ':') ||
		(context.scene != SCENE_FLIGHT_TRAIN && context.scene != SCENE_FLIGHT_COMBAT &&
		 context.scene != SCENE_FLIGHT_BATTLE) ||
		context.difficulty > 2 ||
		(context.mission_mode == 4 && (context.battle >= NUM_BATTLES || context.mission_index >= 8)))
		return false;
	for (const char* name = context.pilot; *name; ++name)
		if (!((*name >= 'a' && *name <= 'z') || (*name >= 'A' && *name <= 'Z') ||
			  (*name >= '0' && *name <= '9') || *name == '_' || *name == '-' || *name == ' '))
			return false;
	PlayerInFlightState player;
	RUNTIME_MissionState state;
	MissionFile header;
	memcpy(&player, bytes + SlotOffset(8), sizeof player);
	memcpy(&state, bytes + SlotOffset(7), sizeof state);
	MissionFile_decode(&header, bytes + SlotOffset(6));
	if (player.object_idx >= NUM_CRAFTS || player.player_fg_idx >= 48 ||
		player.player_spec_num >= NUM_SPECIES || player.hyperin_state || state.end_flag ||
		header.num_fg > 48 || header.num_msg < 0 || header.num_msg > 16 || header.num_goals < 0 ||
		header.num_goals > 4)
		return false;
	for (size_t i = 0; i < NUM_OBJECTS; ++i) {
		FlightObject object;
		memcpy(&object, bytes + SlotOffset(0) + i * sizeof object, sizeof object);
		if (object.ship_idx >= NUM_SPECIES || (i == player.object_idx && !object.ship_idx))
			return false;
	}
	uint32_t hash;
	return MissionHash(context.mission_path, &hash) && hash == context.mission_hash;
}

static uint8_t* Capture(void) {
	uint8_t* payload = calloc(1, PayloadSize());
	if (!payload) {
		free(payload);
		return NULL;
	}
	SaveContext context = { 0 };
	snprintf(context.mission_path, sizeof context.mission_path, "%s", missionfilename);
	shipext_Get_Pilot_Name(context.pilot, sizeof context.pilot);
	snprintf(context.mission_name, sizeof context.mission_name, "%s", shipext_Get_Mission_Name());
	context.pilot_record = pilot_record;
	context.scene = (int16_t)mission_scene;
	context.ship = shipext_Get_Mission_Ship();
	context.launch = shipext_Is_Mission_Launch();
	context.officer = shipext_Get_Mission_Officer();
	context.train_craft = mission.train_craft_type_src;
	context.train_level = mission.train_level;
	context.mission_mode = mission.mission_mode;
	context.difficulty = mission.difficulty;
	context.battle = currentbattle;
	context.mission_index = currentmission;
	context.voice_a = voice_id_a;
	context.voice_b = voice_id_b;
	if (!MissionHash(missionfilename, &context.mission_hash)) {
		free(payload);
		return NULL;
	}
	memcpy(payload, &context, sizeof context);
	MissionFile_encode(TieReplayMissionHeaderImage, &mission_file_header);
	size_t offset = sizeof context;
	for (size_t i = 0; savearrayptrs[i]; ++i) {
		memcpy(payload + offset, savearrayptrs[i], savearraysizes[i]);
		offset += savearraysizes[i];
	}
	/* Never persist native addresses. Rebind these aliases after restoring. */
	for (size_t i = 0; i < NUM_OBJECTS; ++i)
		memset(payload + SlotOffset(0) + i * sizeof(FlightObject) + offsetof(FlightObject, craft_ptr), 0,
			   sizeof(void*));
	memset(payload + SlotOffset(8) + offsetof(PlayerInFlightState, player), 0, sizeof(void*));
	memset(payload + SlotOffset(8) + offsetof(PlayerInFlightState, player_craft), 0, sizeof(void*));
	SaveRegion extra[32];
	MsgHistoryEntry* history = LockHistory();
	if (!history) {
		free(payload);
		return NULL;
	}
	const size_t count = ExtraRegions(extra, history);
	for (size_t i = 0; i < count; ++i) {
		memcpy(payload + offset, extra[i].data, extra[i].size);
		offset += extra[i].size;
	}
	messagehistory = history;
	xmemhdl_Unlock_Handle(messageloghandle);
	TieFile* file = TieStorage_Open(TIE_FILE_ROOT_TEMP, TIMING_FILE, "wb");
	bool ok = file && TieFlightCheckpoint_Write(file);
	if (file && TieStorage_Close(file) != 0)
		ok = false;
	size_t timing_size = 0;
	uint8_t* timing = ok ? ReadAll(TIE_FILE_ROOT_TEMP, TIMING_FILE, &timing_size) : NULL;
	ok = timing && timing_size == TieFlightCheckpoint_Size();
	if (ok)
		memcpy(payload + offset, timing, timing_size);
	free(timing);
	TieStorage_Remove(TIE_FILE_ROOT_TEMP, TIMING_FILE);
	if (!ok) {
		free(payload);
		return NULL;
	}
	return payload;
}

static uint8_t* Load(void) {
	size_t size = 0, payload_size = 0;
	uint8_t* file = ReadAll(TIE_FILE_ROOT_USER, SAVE_FILE, &size);
	const uint8_t* bytes;
	if (!file) {
		Notify("No quicksave found (or the file could not be read).");
		return NULL;
	}
	if (!TieQuicksave_Unpack(file, size, Layout(), &bytes, &payload_size) || payload_size != PayloadSize() ||
		!Validate(bytes)) {
		free(file);
		Notify("Quicksave incompatible or damaged. Check game/flight settings.");
		return NULL;
	}
	uint8_t* payload = malloc(payload_size);
	if (payload)
		memcpy(payload, bytes, payload_size);
	free(file);
	return payload;
}

static void ApplyContext(const SaveContext* context) {
	shipext_Set_Pilot_Name(context->pilot);
	pilot_record = context->pilot_record;
	shipext_Set_Mission_Name(context->mission_name);
	shipext_Set_Mission_Ship(context->ship);
	shipext_Set_Mission_Launch(context->launch);
	shipext_Set_Mission_Officer(context->officer);
	snprintf(missionfilename, sizeof missionfilename, "%s", context->mission_path);
	snprintf(pilotname, sizeof pilotname, "%s.tfr", context->pilot);
	mission.train_craft_type_src = context->train_craft;
	mission.train_level = context->train_level;
	mission.mission_mode = context->mission_mode;
	mission.difficulty = context->difficulty;
	currentbattle = context->battle;
	currentmission = context->mission_index;
	voice_id_a = context->voice_a;
	voice_id_b = context->voice_b;
}

static bool RestoreState(const uint8_t* payload, MsgHistoryEntry* history) {
	const size_t timing_offset = sizeof(SaveContext) + CoreSize();
	if (TieStorage_WriteAllAtomic(TIE_FILE_ROOT_TEMP, TIMING_FILE, payload + timing_offset,
								  TieFlightCheckpoint_Size()) != 0)
		return false;
	TieFile* timing = TieStorage_Open(TIE_FILE_ROOT_TEMP, TIMING_FILE, "rb");
	const bool ok = timing && TieFlightCheckpoint_Read(timing);
	if (timing)
		TieStorage_Close(timing);
	TieStorage_Remove(TIE_FILE_ROOT_TEMP, TIMING_FILE);
	if (!ok)
		return false; /* Engine regions remain untouched on timing validation failure. */
	SaveContext context;
	memcpy(&context, payload, sizeof context);
	ApplyContext(&context);
	size_t offset = sizeof context;
	for (size_t i = 0; savearrayptrs[i]; ++i) {
		memcpy(savearrayptrs[i], payload + offset, savearraysizes[i]);
		offset += savearraysizes[i];
	}
	SaveRegion extra[32];
	const size_t count = ExtraRegions(extra, history);
	for (size_t i = 0; i < count; ++i) {
		memcpy(extra[i].data, payload + offset, extra[i].size);
		offset += extra[i].size;
	}
	messagehistory = history;
	MissionFile_decode(&mission_file_header, TieReplayMissionHeaderImage);
	TieFlightCheckpoint_RebindPointers();
	/* A restored timeline starts a new recorder segment. Never append rewound
	 * state to an existing input tape whose starting checkpoint no longer fits. */
	recordingreplay = 0;
	replayavailable = 0;
	replaybuffercnt = 0;
	replaytotalcnt = 0;
	replayptr = replaybufferstart;
	inputkey = inputdeltax = inputdeltay = inputdeltaroll = inputbuttons = 0;
	inputthrottle = UINT32_MAX;
	TieInput_BlockKeyboard();
	TieInput_ResetThrottle();
	TieMouseFlight_Reset();
	TieFlightClock_Rebase();
	tickcounter = 0;
	calcframerate = 0;
	fullupdateflag = 1;
	lastpilotpaneldraw = -1;
	/* Flight state changed, not species/model storage. The normal mission
	 * loader already advanced the asset generation during startup resume.
	 * Advancing it here would destroy uploaded scene meshes and attempt to
	 * rebuild them from model-cache CPU render data released after upload. */
	return true;
}

static bool Restore(const uint8_t* payload) {
	/* Resolve and validate the live allocation before changing any state. */
	MsgHistoryEntry* history = LockHistory();
	if (!history)
		return false;
	const bool ok = RestoreState(payload, history);
	xmemhdl_Unlock_Handle(messageloghandle);
	return ok;
}

void TieQuicksave_Request(bool load) { request = load ? 2 : 1; }
void TieQuicksave_SetMissionScene(int scene) { mission_scene = scene; }
bool TieQuicksave_ResumePending(void) { return resume_payload != NULL; }

void TieQuicksave_PrepareMission(void) {
	if (resume_payload) {
		SaveContext context;
		memcpy(&context, resume_payload, sizeof context);
		ApplyContext(&context);
	}
}

bool TieQuicksave_RestorePending(void) {
	if (!resume_payload)
		return false;
	const bool ok = Restore(resume_payload);
	free(resume_payload);
	resume_payload = NULL;
	Notify(ok ? "Quicksave loaded." : "Quicksave could not be restored.");
	return ok;
}

bool TieQuicksave_Service(void) {
	const int operation = request;
	request = 0;
	if (!operation)
		return false;
	const bool in_flight = maingameflag && !replayviewmode && !hyperspaceflag &&
						   TieFlightScreen_Active() == TIE_FLIGHT_SCREEN_NORMAL && !TieFlightPause_IsActive();
	if (!in_flight && !(operation == 2 && TieMainMenu_Active())) {
		Notify("Quicksave/load is available in live flight or at the concourse.");
		return false;
	}
	if (operation == 1) {
		if (mission.end_flag || pstate.object_idx >= NUM_CRAFTS || !pstate.player_craft ||
			pstate.hyperin_state || !(pstate.player_craft->status_flags & 0x20)) {
			Notify("Cannot quicksave during a mission transition.");
			return false;
		}
		uint8_t* payload = Capture();
		uint8_t* file = NULL;
		size_t size = 0;
		const bool ok = payload && Validate(payload) &&
						TieQuicksave_Pack(payload, PayloadSize(), Layout(), &file, &size) &&
						TieStorage_WriteAllAtomic(TIE_FILE_ROOT_USER, SAVE_FILE, file, size) == 0;
		free(file);
		free(payload);
		Notify(ok ? "Quicksave saved." : "Quicksave failed; previous save kept.");
		return false;
	}
	uint8_t* payload = Load();
	if (!payload)
		return false;
	SaveContext context;
	memcpy(&context, payload, sizeof context);
	if (in_flight) {
		char pilot[17];
		shipext_Get_Pilot_Name(pilot, sizeof pilot);
		if (strcmp(context.mission_path, missionfilename) || strcmp(context.pilot, pilot) ||
			context.train_craft != mission.train_craft_type_src) {
			Notify("Return to the concourse to resume this quicksave.");
			free(payload);
			return false;
		}
		const bool ok = Restore(payload);
		free(payload);
		Notify(ok ? "Quicksave loaded." : "Quicksave could not be restored.");
		return ok;
	}
	if (!shipext_Load_Pilot(context.pilot)) {
		free(payload);
		Notify("The quicksave's pilot could not be loaded.");
		return false;
	}
	free(resume_payload);
	resume_payload = payload;
	TieInput_ClearKeys();
	xerror_Set_Landru_Exit(context.scene);
	Notify("Resuming quicksave...");
	return false;
}

void TieQuicksave_Shutdown(void) {
	free(resume_payload);
	resume_payload = NULL;
	request = 0;
	status_pending = false;
	mission_scene = 0;
}
