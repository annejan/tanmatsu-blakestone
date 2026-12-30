# SPDX-FileCopyrightText: 2026 Anne Jan Brouwer
# SPDX-License-Identifier: GPL-2.0-or-later
#
# The changes to bstone's files, made in copies (copy_sources.cmake).

# ---- The machine --------------------------------------------------------------

# bs_sys.cpp calls it. The log goes to the port's own.
bs_patch(3d_main.cpp
# Escape in the menu goes back to the game. LOGOFF leaves it.
"constexpr auto gp_quit_on_escape_cvar_default = true@SEMI@"
"constexpr auto gp_quit_on_escape_cvar_default = false@SEMI@"
# trunc() and modf() are calls, a cast is one instruction.
"	return std::trunc(value)@SEMI@"
"	return static_cast<double>(static_cast<int>(value))@SEMI@"
"	double integral@SEMI@
	return std::modf(value, &integral)@SEMI@"
"	return value - static_cast<double>(static_cast<int>(value))@SEMI@"
"int main(
	int argc,
	char* argv@LB@@RB@)
{"
"int bstone_main(
	int argc,
	char* argv@LB@@RB@)
{"
"		auto mt_task_manager = bstone::make_mt_task_manager(1, 4096)@SEMI@
		mt_task_manager_ = mt_task_manager.get()@SEMI@
"
""
# There is a screen to read it on, and no program that opens a file.
"		const auto has_log_file = bstone::fs::is_regular_file_exists(log_file_path.c_str())@SEMI@"
"		const auto has_log_file = false@SEMI@"
"					bstone::process::open_file_or_url(logger_open_param.file_path)@SEMI@"
""
"	const auto delay_ms = std::chrono::milliseconds{milliseconds}@SEMI@
	std::this_thread::sleep_for(delay_ms)@SEMI@"
"	bs_sleep_us(milliseconds * std::int64_t{1000})@SEMI@"
)
bs_patch(3d_draw.cpp
"	using Clock = std::chrono::steady_clock@SEMI@
	using TimePoint = Clock::time_point@SEMI@
"
""
"	static TimePoint last_time_point{}@SEMI@
	const TimePoint time_point = Clock::now()@SEMI@
	const long long diff_ns = std::chrono::duration_cast<std::chrono::nanoseconds>(time_point - last_time_point).count()@SEMI@"
"	static long long last_time_point = 0@SEMI@
	const long long time_point = bs_now_us()@SEMI@
	const long long diff_ns = (time_point - last_time_point) * 1000@SEMI@"
"	const std::chrono::nanoseconds delay{(one_second_ns - period_counter) / TickBase}@SEMI@
	std::this_thread::sleep_for(delay)@SEMI@"
"	bs_sleep_us((one_second_ns - period_counter) / TickBase / 1000)@SEMI@"
# The time of each part of a picture, for the script's speed line.
"void ThreeDRefresh()
{
	spotvis = SpotVis{}@SEMI@"
"template<typename TFunc>
static void bs_timed(int part, TFunc func)
{
	const auto start = bs_now_us()@SEMI@
	func()@SEMI@
	bs_part(part, bs_now_us() - start)@SEMI@
}
#define WallRefresh() bs_timed(3, WallRefresh)
#define DrawPlanes() bs_timed(4, DrawPlanes)
#define DrawScaleds() bs_timed(5, DrawScaleds)

static void bs_draw_view()@SEMI@

void ThreeDRefresh()
{
	bs_timed(6, bs_draw_view)@SEMI@
	VL_RefreshScreen()@SEMI@
	frameon++@SEMI@
}

static void bs_draw_view()
{
	spotvis = SpotVis{}@SEMI@"
"		DrawRadar()@SEMI@
	}

	// BBi
	VL_RefreshScreen()@SEMI@

	frameon++@SEMI@
}"
"		DrawRadar()@SEMI@
	}
}"
)
bs_patch(id_us.cpp
"		using Clock = std::chrono::system_clock@SEMI@
"
""
"		const auto ticks = (Clock::now() - Clock::time_point()).count()@SEMI@"
"		const auto ticks = bs_now_us() / 1000@SEMI@"
)

# ---- Video --------------------------------------------------------------------

bs_patch(id_vl.cpp
# As on a VGA card: until the picture has come round so many times. A sleep of
# that length after each picture made the statistics take a third longer.
"	sys_sleep_for(1000 * vbls / TickBase)@SEMI@"
"	bs_wait_retrace(vbls)@SEMI@"
"			g_video = bstone::make_hw_video()@SEMI@"
"			g_video = bstone::make_port_video()@SEMI@"
"			g_video = bstone::make_sw_video(
				*bstone::globals::sys_video_mgr,
				*bstone::globals::sys_window_mgr)@SEMI@"
"			g_video = bstone::make_port_video()@SEMI@"
"	vid_check_vsync()@SEMI@

"
""
# Screenshots.
"class SaveScreenshotMtTask final :"
"#if 0
class SaveScreenshotMtTask final :"
"SaveScreenshotMtTasks vid_save_screenshot_mt_tasks{}@SEMI@"
"#endif"
"void vid_schedule_save_screenshot_task(
	int width,
	int height,
	int stride_rgb_888,
	ScreenshotBuffer&& src_pixels_rgb_888,
	bool is_flipped_vertically)
try {"
"#if 0
void vid_schedule_save_screenshot_task(
	int width,
	int height,
	int stride_rgb_888,
	ScreenshotBuffer&& src_pixels_rgb_888,
	bool is_flipped_vertically)
try {"
"void vid_take_screenshot()
try
{
	vid_is_take_screenshot_scheduled = false@SEMI@"
"#endif
void vid_take_screenshot()
try
{
	vid_is_take_screenshot_scheduled = false@SEMI@"
)

# ---- Sound --------------------------------------------------------------------

bs_patch(bstone_audio_mixer.cpp
"#include \"bstone_oal_audio_mixer.h\"
"
""
"#include \"bstone_system_audio_mixer.h\"
"
""
"			return std::make_unique<SystemAudioMixer>(param)@SEMI@"
"			return make_port_mixer(param)@SEMI@"
"			return std::make_unique<OalAudioMixer>(param)@SEMI@"
"			return make_port_mixer(param)@SEMI@"
)
bs_patch(bstone_opl3.cpp
"			return make_nuked_opl3()@SEMI@"
"			return make_dbopl_opl3()@SEMI@"
)

# The chip starts anew for each AdLib effect, and each start looked for its 62
# attack rates one sample at a time: 20 million rounds, half a second on the
# badge. Most rounds only add to the counter. All of those in one step: 10000
# rounds and the same rates.
bs_patch(dosbox/dbopl.cpp
"			while ( volume > 0 && samples < original * 2 ) {
				count += guessAdd@SEMI@"
"			while ( volume > 0 && samples < original * 2 ) {
				if ( count + guessAdd <= RATE_MASK ) {
					Bit32s skip = (Bit32s)( ( RATE_MASK - count ) / guessAdd )@SEMI@
					if ( skip > original * 2 - samples - 1 )
						skip = original * 2 - samples - 1@SEMI@
					count += skip * guessAdd@SEMI@
					samples += skip@SEMI@
				}
				count += guessAdd@SEMI@"
)
# A new effect of the menus or of the player ends the one before it, as in the
# original and as bstone does it for all others. This call only forgot the old one.
bs_patch(id_sd.cpp
"	voice_group.stop_and_remove_voice(voice)@SEMI@"
"	voice_group.stop_voice(voice)@SEMI@"
)

# ---- Files --------------------------------------------------------------------

bs_patch(bstone_logger.cpp
"LoggerUPtr make_logger(const LoggerOpenParam& param)"
"LoggerUPtr make_logger_with_a_thread(const LoggerOpenParam& param)"
)

# ---- What is left out ---------------------------------------------------------

# The tools that write the games' pictures and sounds to files.
bs_patch(id_ca.cpp
"	constexpr auto buffer_size = 16384@SEMI@"
"	constexpr auto buffer_size = 32768@SEMI@"
"void ca_extract_vga_palette(const std::string& destination_dir)
{"
"#if 0
void ca_extract_vga_palette(const std::string& destination_dir)
{"
"	ca_extract_levels(destination_dir)@SEMI@
}
"
"	ca_extract_levels(destination_dir)@SEMI@
}
#endif
"
)
bs_patch(jm_free.cpp
"	lightsource = colormap@SEMI@"
"#ifdef BS_FLOAT
	lightsource = bs_fast_shades(colormap, sizeof(colormap))@SEMI@
#else
	lightsource = colormap@SEMI@
#endif"
"
	check_for_extract_options()@SEMI@"
""
"void check_for_extract_options()
{"
"#if 0
void check_for_extract_options()
{"
"void InitGame()
{"
"#endif

void InitGame()
{"
# The port says where the games are: no search on a PC.
"			bstone::fs_utils::get_working_dir())@SEMI@"
"			data_dir_)@SEMI@"
"		const auto content_path = bstone::make_content_path(bstone::ContentPathProvider::gog)@SEMI@"
"		const auto content_path = bstone::AssetPath{}@SEMI@"
"		const auto content_path = bstone::make_content_path(bstone::ContentPathProvider::steam)@SEMI@"
"		const auto content_path = bstone::AssetPath{}@SEMI@"
)

# ---- Controls: the keyboard alone, a gamepad alone, a mouse --------------------

bs_patch(3d_play.cpp
# The questions of quick save and quick load stay on top of the game.
"		if (scan < ScanCode::sc_f8)
		{
			vid_is_hud = true@SEMI@
			VW_FadeOut()@SEMI@
			vid_is_hud = false@SEMI@
		}
"
"		if (scan < ScanCode::sc_f8)
		{
			vid_is_hud = true@SEMI@
			VW_FadeOut()@SEMI@
			vid_is_hud = false@SEMI@
		}
		else
		{
			vid_set_ui_mask_3d(false)@SEMI@
			vid_is_hud = true@SEMI@
		}
"
"		ClearSplitVWB()@SEMI@
		US_ControlPanel(scan)@SEMI@
"
"		ClearSplitVWB()@SEMI@
		US_ControlPanel(scan)@SEMI@
		vid_is_hud = false@SEMI@
"
"	CalcTics()@SEMI@

	// BBi
	in_handle_events()@SEMI@
	//
	// get button states"
"	CalcTics()@SEMI@

	// BBi
	bs_in_play(true)@SEMI@
	in_handle_events()@SEMI@
	bs_in_play(false)@SEMI@
	//
	// get button states"
"		PollMouseMove()@SEMI@
	}

	//
	// bound movement to a maximum"
"		PollMouseMove()@SEMI@
	}

	bs_pad_sticks(static_cast<int>(tics), in_is_binding_pressed(e_bi_run) != gp_is_always_run(),
		controlx, controly, strafe_value)@SEMI@

	//
	// bound movement to a maximum"
)
# The arrow keys walk as well, the badge's six function keys hold quick save
# and quick load, and no key lets go of the mouse or takes a screenshot.
bs_patch(id_in.cpp
"	in_bindings@LB@e_bi_forward@RB@@LB@0@RB@ = ScanCode::sc_w@SEMI@"
"	in_bindings@LB@e_bi_forward@RB@@LB@0@RB@ = ScanCode::sc_w@SEMI@
	in_bindings@LB@e_bi_forward@RB@@LB@1@RB@ = ScanCode::sc_up_arrow@SEMI@
	in_bindings@LB@e_bi_backward@RB@@LB@1@RB@ = ScanCode::sc_down_arrow@SEMI@"
"	in_bindings@LB@e_bi_controls@RB@@LB@0@RB@ = ScanCode::sc_f6@SEMI@
"
""
"	in_bindings@LB@e_bi_quick_save@RB@@LB@0@RB@ = ScanCode::sc_f8@SEMI@"
"	in_bindings@LB@e_bi_quick_save@RB@@LB@0@RB@ = ScanCode::sc_f8@SEMI@
	in_bindings@LB@e_bi_quick_save@RB@@LB@1@RB@ = ScanCode::sc_f5@SEMI@
	in_bindings@LB@e_bi_quick_load@RB@@LB@1@RB@ = ScanCode::sc_f6@SEMI@"
"	in_bindings@LB@e_bi_grab_mouse@RB@@LB@0@RB@ = ScanCode::sc_u@SEMI@

"
""
"	in_bindings@LB@e_bi_take_screenshot@RB@@LB@0@RB@ = ScanCode::sc_f5@SEMI@
"
""
"		if (!in_is_mouse_grabbed)
		{
			if (in_grab_mouse(true))
			{
				apply_key = false@SEMI@"
"		if (!in_is_mouse_grabbed)
		{
			if (false)
			{
				apply_key = false@SEMI@"
)
# A question: Enter or the left button is yes, the right button is no.
bs_patch(3d_menu.cpp
"      Quit to DOS?"
"   Leave the game?"
"	} while (!Keyboard@LB@ScanCode::sc_y@RB@ && !Keyboard@LB@ScanCode::sc_n@RB@ && !Keyboard@LB@ScanCode::sc_escape@RB@)@SEMI@


	if (Keyboard@LB@ScanCode::sc_y@RB@)
	{"
"	} while (!bs_yes() && !Keyboard@LB@ScanCode::sc_n@RB@ && !Keyboard@LB@ScanCode::sc_escape@RB@ && !Keyboard@LB@ScanCode::sc_mouse_right@RB@)@SEMI@


	if (bs_yes())
	{"
"	while (Keyboard@LB@ScanCode::sc_y@RB@ || Keyboard@LB@ScanCode::sc_n@RB@ || Keyboard@LB@ScanCode::sc_escape@RB@)
	{"
"	while (bs_yes() || Keyboard@LB@ScanCode::sc_n@RB@ || Keyboard@LB@ScanCode::sc_escape@RB@ || Keyboard@LB@ScanCode::sc_mouse_right@RB@)
	{"
"std::int16_t Confirm(
	const char* string)
{"
"static bool bs_yes()
{
	return Keyboard@LB@ScanCode::sc_y@RB@ || Keyboard@LB@ScanCode::sc_return@RB@ || Keyboard@LB@ScanCode::sc_mouse_left@RB@@SEMI@
}

std::int16_t Confirm(
	const char* string)
{"
"#define box_on item_i->cursor.on
"
"#define box_on item_i->cursor.on
	const BsMenuShown shown{item_i->amount}@SEMI@
"
# A gamepad has no letters: a new save has a name already.
"			strcpy(input, &SaveGameNames@LB@which@RB@@LB@0@RB@)@SEMI@

			auto name = get_saved_game_base_name()@SEMI@"
"			strcpy(input, &SaveGameNames@LB@which@RB@@LB@0@RB@)@SEMI@
			if (input@LB@0@RB@ == 0)
			{
				if (get_assets_info().is_ps())
				{
					snprintf(input, sizeof(input), \"AREA %d\", gamestate.mapon + 1)@SEMI@
				}
				else
				{
					snprintf(input, sizeof(input), \"MISSION %d FLOOR %d\", gamestate.episode + 1, gamestate.mapon)@SEMI@
				}
			}

			auto name = get_saved_game_base_name()@SEMI@"
# The menus lose what a badge does not have: renderers, windows, textures,
# sound drivers and OPL chips to choose.
"	mvl_mode,
	mvl_texturing,
	mvl_widescreen,"
"	mvl_widescreen,"
"CP_iteminfo video_items = {MENU_X, MENU_Y + 30, 5, 0,"
"CP_iteminfo video_items = {MENU_X, MENU_Y + 30, 3, 0,"
"	{AT_ENABLED, \"MODE\", video_menu_mode_routine},
	{AT_ENABLED, \"TEXTURING\", texturing_routine},
"
""
"		\"CHANGES THE VIDEO MODE\",
		\"CHANGES TEXTURING OPTIONS\",
"
""
"				case mvl_mode:
				case mvl_texturing:
				case mvl_filler_color:"
"				case mvl_filler_color:"
"			case mvl_mode:
			case mvl_texturing:
				video_draw_menu()@SEMI@
				MenuFadeIn()@SEMI@
				WaitKeyUp()@SEMI@
				break@SEMI@
"
""
"CP_iteminfo SndItems = {SM_X, SM_Y, 6, 0,"
"CP_iteminfo SndItems = {SM_X, SM_Y, 4, 0,"
"	{AT_ENABLED, \"DRIVER\", 0},
	{AT_ENABLED, \"OPL3 TYPE\", 0},
"
""
"	SndMenu@LB@4@RB@.carousel_func_ = sound_driver_carousel@SEMI@
	SndMenu@LB@5@RB@.carousel_func_ = sound_opl3_type_carousel@SEMI@
"
""
)
bs_patch(id_us_1.cpp
"			case ScanCode::sc_return:
				strcpy(buf, s)@SEMI@"
"			case ScanCode::sc_return:
			case ScanCode::sc_mouse_left:
				strcpy(buf, s)@SEMI@"
"			case ScanCode::sc_escape:
				if (escok)"
"			case ScanCode::sc_escape:
			case ScanCode::sc_mouse_right:
				if (escok)"
# The two strings overlap.
"					strcpy(s + cursor - 1, s + cursor)@SEMI@"
"					memmove(s + cursor - 1, s + cursor, strlen(s + cursor) + 1)@SEMI@"
)
bs_patch(3d_inter.cpp
"		US_LineInput(PrintX, PrintY, Scores@LB@n@RB@.name, nullptr, true, MaxHighName, 100)@SEMI@"
"		static char bs_name@LB@@RB@ = \"BLAKE STONE\"@SEMI@
		US_LineInput(PrintX, PrintY, Scores@LB@n@RB@.name, bs_name, true, MaxHighName, 100)@SEMI@"
)
# The elevator and the teleporter. For the scripts: which floor is chosen, once
# the statistics have been counted. Before that a key only ends the counting.
bs_patch(3d_agent.cpp
"		CalcTics()@SEMI@
		IN_ClearKeysDown()@SEMI@

		in_handle_events()@SEMI@"
"		CalcTics()@SEMI@
		IN_ClearKeysDown()@SEMI@

		bs_elevator_shows(draw_stats ? -1 : cursor_target_floor)@SEMI@
		in_handle_events()@SEMI@"
"	IN_ClearKeysDown()@SEMI@

	return result@SEMI@"
"	IN_ClearKeysDown()@SEMI@
	bs_elevator_shows(-1)@SEMI@

	return result@SEMI@"
"		CalcTics()@SEMI@

		// BBi
		in_handle_events()@SEMI@"
"		CalcTics()@SEMI@

		bs_elevator_shows(screenfaded ? -1 : tpNum)@SEMI@
		in_handle_events()@SEMI@"
"	IN_ClearKeysDown()@SEMI@

	return rt_code@SEMI@"
"	IN_ClearKeysDown()@SEMI@
	bs_elevator_shows(-1)@SEMI@

	return rt_code@SEMI@"
"			Keyboard@LB@ScanCode::sc_space@RB@ ||
			Keyboard@LB@ScanCode::sc_mouse_left@RB@ ||"
"			Keyboard@LB@ScanCode::sc_space@RB@ ||
			Keyboard@LB@ScanCode::sc_return@RB@ ||
			Keyboard@LB@ScanCode::sc_mouse_left@RB@ ||"
"		if (Keyboard@LB@ScanCode::sc_escape@RB@ || buttonstate@LB@bt_strafe@RB@)"
"		int bs_mouse_x = 0@SEMI@
		int bs_mouse_y = 0@SEMI@
		in_get_mouse_deltas(bs_mouse_x, bs_mouse_y)@SEMI@
		in_clear_mouse_deltas()@SEMI@
		if (bs_mouse_x < -10 || bs_mouse_x > 10)
		{
			controlx = bs_mouse_x < 0 ? -1 : 1@SEMI@
		}
		else if (bs_mouse_y < -10 || bs_mouse_y > 10)
		{
			controly = bs_mouse_y < 0 ? -1 : 1@SEMI@
		}

		if (Keyboard@LB@ScanCode::sc_escape@RB@ || Keyboard@LB@ScanCode::sc_mouse_right@RB@ || buttonstate@LB@bt_strafe@RB@)"
"		else if (Keyboard@LB@ScanCode::sc_return@RB@ || buttonstate@LB@bt_attack@RB@)"
"		else if (Keyboard@LB@ScanCode::sc_return@RB@ || Keyboard@LB@ScanCode::sc_space@RB@ || Keyboard@LB@ScanCode::sc_mouse_left@RB@ || buttonstate@LB@bt_attack@RB@)"
)

# ---- Speed ---------------------------------------------------------------------

# floor(), trunc() and modf() are calls. A cast is one instruction, and rounds
# to zero as well.
bs_patch(d3_dr2.cpp
"	return value < 0 ? std::floor(value) : std::trunc(value)@SEMI@"
"	const auto whole = static_cast<double>(static_cast<int>(value))@SEMI@
	return whole > value ? whole - 1 : whole@SEMI@"
"	double integral@SEMI@
	return std::modf(1 + value, &integral)@SEMI@"
"	const double moved = 1 + value@SEMI@
	return moved - static_cast<double>(static_cast<int>(moved))@SEMI@"
)

# With `double` as float (bs_prefix.h) the functions for eight bytes have no
# type. Nothing calls them: the files of the games have no such numbers.
bs_patch(bstone_binary_reader.cpp
"static_assert(std::numeric_limits<double>::is_iec559 && sizeof(double) == 8, \"Unsupported `double` type.\")@SEMI@
"
""
"double BinaryReader::read_b64() const
{
	return BinaryReaderDetail::generic_read<double>(*stream_)@SEMI@
}
"
""
)
bs_patch(bstone_binary_writer.cpp
"static_assert(std::numeric_limits<double>::is_iec559 && sizeof(double) == 8, \"Unsupported `double` type.\")@SEMI@
"
""
"void BinaryWriter::write_b64(double value) const
{
	BinaryWriterDetail::generic_write(*stream_, value)@SEMI@
}
"
""
)
bs_patch(bstone_memory_binary_reader.cpp
"double MemoryBinaryReader::read_r64()
{
	return read<double>()@SEMI@
}
"
""
)

# ---- Mistakes ------------------------------------------------------------------

# clear() keeps the memory, and InitMsgCache() writes zeros over the vector:
# 7.6 KB were lost at each change of floor.
bs_patch(3d_act1.cpp
"		ci->mSeg.clear()@SEMI@

		ch_ptr = (char*)ci@SEMI@"
"		mCacheInfo::MSeg().swap(ci->mSeg)@SEMI@

		ch_ptr = (char*)ci@SEMI@"
)
# The game keeps numbers above nodir in it.
bs_patch(3d_def.h
"enum dirtype
{"
"enum dirtype : int
{"
)

# ---- Reading from the card ------------------------------------------------------

bs_patch(bstone_file_posix.cpp
"	return ::read(handle_, buffer, static_cast<size_t>(size))@SEMI@"
"	return bs_read(handle_, buffer, size)@SEMI@"
"::read(handle_, &dst_bytes@LB@dst_index@RB@, static_cast<size_t>(to_read_size))@SEMI@"
"bs_read(handle_, &dst_bytes@LB@dst_index@RB@, to_read_size)@SEMI@"
)

# ---- No Vulkan ----------------------------------------------------------------

bs_patch(bstone_sys_video_mgr.h
"#include \"bstone_sys_vulkan_mgr.h\"
"
"namespace bstone::sys { class VulkanMgr@SEMI@ }
")

# ---- Faults of the engine -----------------------------------------------------

# F7 ends the game: nobody killed the player, and there is nobody to turn to.
bs_patch(3d_game.cpp
"	iangle = CalcAngle(player, killerobj)@SEMI@"
"	iangle = killerobj ? CalcAngle(player, killerobj) : player->angle@SEMI@"
)
