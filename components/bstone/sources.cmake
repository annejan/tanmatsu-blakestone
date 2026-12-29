# SPDX-FileCopyrightText: 2026 Anne Jan Brouwer
# SPDX-License-Identifier: MIT
#
# The files of bstone that the port builds, from src/bstone/src. Not here:
# the renderers for a GPU, SDL, OpenAL, the tools that take pictures and
# sounds out of the games, and what port/ replaces (the log, the timer, the
# software video, the mixer and the drawing loops).

set(BS_ENGINE_SOURCES
    3d_act1.cpp 3d_act2.cpp 3d_agent.cpp 3d_debug.cpp 3d_draw.cpp 3d_game.cpp 3d_inter.cpp 3d_main.cpp 3d_menu.cpp
    3d_msgs.cpp 3d_play.cpp 3d_state.cpp
    bstone_adlib_decoder.cpp bstone_adlib_music_decoder.cpp bstone_adlib_sfx_decoder.cpp
    bstone_algorithm.cpp bstone_api_string.cpp bstone_archiver.cpp bstone_array.cpp bstone_auto_arena_resource.cpp bstone_ts_auto_arena_resource.cpp bstone_ascii.cpp bstone_assert.cpp
    bstone_atomic_flag.cpp bstone_audio_content_mgr.cpp bstone_audio_decoder.cpp bstone_audio_mixer.cpp
    bstone_audio_mixer_utils.cpp bstone_audio_mixer_validator.cpp bstone_audio_mixer_voice_handle.cpp bstone_audio_sample_converter.cpp
    bstone_binary_reader.cpp bstone_binary_writer.cpp
    bstone_ccmd.cpp bstone_ccmd_action.cpp bstone_ccmd_mgr.cpp bstone_char_conv.cpp bstone_char_hasher.cpp
    bstone_char_traits.cpp bstone_cl.cpp bstone_configurations.cpp bstone_crc32.cpp bstone_cvalidator.cpp
    bstone_cvar.cpp bstone_cvar_mgr.cpp bstone_cvar_string.cpp bstone_cxx.cpp bstone_encoding.cpp
    bstone_endian.cpp bstone_exception.cpp bstone_exception_utils.cpp bstone_extent_2d.cpp bstone_file.cpp
    bstone_file_posix.cpp bstone_file_stream.cpp bstone_fixed_pool_resource.cpp bstone_fizzle_fx.cpp
    bstone_format_string.cpp bstone_four_cc.cpp bstone_fs.cpp bstone_fs_posix.cpp bstone_fs_utils.cpp
    bstone_generic_fizzle_fx.cpp bstone_generic_pool_resource.cpp bstone_globals.cpp bstone_logger.cpp
    bstone_memory.cpp bstone_memory_binary_reader.cpp bstone_memory_pool_bitmap.cpp bstone_memory_resource.cpp
    bstone_memory_stream.cpp bstone_offset_2d.cpp bstone_opl3.cpp bstone_page_mgr.cpp bstone_pcm_audio_decoder.cpp
    bstone_pc_speaker_audio_decoder.cpp bstone_posix_string.cpp bstone_ps_fizzle_fx.cpp bstone_rgb8.cpp
    bstone_rlew_decoder.cpp bstone_saved_game.cpp bstone_scope_exit.cpp bstone_sha1.cpp
    bstone_single_pool_resource.cpp bstone_source_location.cpp bstone_span.cpp bstone_sprite.cpp
    bstone_sprite_cache.cpp bstone_static_memory_stream.cpp bstone_static_ro_memory_stream.cpp bstone_stream.cpp
    bstone_string.cpp bstone_string_helper.cpp bstone_string_view.cpp
    bstone_sys_audio_mgr.cpp bstone_sys_color.cpp bstone_sys_display_mode.cpp bstone_sys_event.cpp
    bstone_sys_event_mgr.cpp bstone_sys_keyboard_key.cpp bstone_sys_logger.cpp bstone_sys_message_box.cpp
    bstone_sys_mouse.cpp bstone_sys_mouse_mgr.cpp bstone_sys_polling_audio_device.cpp bstone_sys_special_path.cpp
    bstone_sys_system_mgr.cpp bstone_sys_video_mgr.cpp bstone_sys_vulkan_mgr.cpp bstone_sys_window_mgr.cpp
    bstone_text_reader.cpp bstone_text_writer.cpp bstone_time.cpp bstone_unicode.cpp bstone_unique_resource.cpp
    bstone_utf16.cpp bstone_utf8.cpp bstone_utf.cpp bstone_utility.cpp bstone_version.cpp bstone_video.cpp
    bstone_video_cvars.cpp bstone_voice_group.cpp bstone_zstring_view.cpp
    colormap.cpp id_ca.cpp id_in.cpp id_sd.cpp id_us_1.cpp id_us.cpp id_vh.cpp id_vl.cpp jm_free.cpp
    jm_lzh.cpp jm_tp.cpp movie.cpp scale.cpp stub.cpp vgapal.cpp
)
# The sound chip keeps its own arithmetic: its tables need more than a float.
set(BS_OPL_SOURCES bstone_dosbox_dbopl.cpp dosbox/dbopl.cpp dosbox/mixer.cpp)
# bstone's own drawing loops, only for the PC build that compares pictures.
set(BS_REFERENCE_SOURCES 3d_draw2.cpp 3d_scale.cpp d3_d2.cpp d3_dr2.cpp markhack.cpp)
# Ours, the same on the badge and on a PC.
set(BS_PORT_SOURCES port/bs_mixer.cpp port/bs_pad.cpp port/bs_script.cpp port/bs_sys.cpp port/bs_video.cpp)
set(BS_DRAW_SOURCES port/bs_draw.cpp port/bs_rays.cpp)
