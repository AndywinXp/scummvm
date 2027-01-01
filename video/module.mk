MODULE := video

MODULE_OBJS := \
	3do_decoder.o \
	4xm_decoder.o \
	4xm_utils.o \
	asf.o \
	asf_decoder.o \
	avi_decoder.o \
	dxa_decoder.o \
	flic_decoder.o \
	mpegps_decoder.o \
	mve_decoder.o \
	paco_decoder.o \
	psx_decoder.o \
	qt_decoder.o \
	qtvr_decoder.o \
	smk_decoder.o \
	subtitles.o \
	video_decoder.o

# The QuickTime runtime
MODULE_OBJS += \
	quicktime/api.o \
	quicktime/codecs/adapter.o \
	quicktime/codecs/bmp_qt.o \
	quicktime/codecs/cinepak_half.o \
	quicktime/codecs/cinepak_qt.o \
	quicktime/codecs/decompressor.o \
	quicktime/codecs/flic_qt.o \
	quicktime/codecs/gif_qt.o \
	quicktime/codecs/h263_decoder.o \
	quicktime/codecs/h263_idct.o \
	quicktime/codecs/h263_macroblock.o \
	quicktime/codecs/h263_output.o \
	quicktime/codecs/h263_predict.o \
	quicktime/codecs/h263_qt.o \
	quicktime/codecs/h263_tables.o \
	quicktime/codecs/indeo3_convert.o \
	quicktime/codecs/indeo3_planar_qt.o \
	quicktime/codecs/indeo3_planes.o \
	quicktime/codecs/indeo3_qt.o \
	quicktime/codecs/indeo3_tables.o \
	quicktime/codecs/indeo4_qt.o \
	quicktime/codecs/jpeg_qt.o \
	quicktime/codecs/mjpeg_qt.o \
	quicktime/codecs/msvc_qt.o \
	quicktime/codecs/profiles.o \
	quicktime/codecs/raw_qt.o \
	quicktime/codecs/rle_qt.o \
	quicktime/codecs/rpza_qt.o \
	quicktime/codecs/smc_qt.o \
	quicktime/codecs/svq1_decoder.o \
	quicktime/codecs/svq1_qt.o \
	quicktime/codecs/svq1_tables.o \
	quicktime/codecs/svq1_watermark.o \
	quicktime/codecs/svq3_decoder.o \
	quicktime/codecs/svq3_dsp.o \
	quicktime/codecs/svq3_header.o \
	quicktime/codecs/svq3_macroblock.o \
	quicktime/codecs/svq3_motion.o \
	quicktime/codecs/svq3_qt.o \
	quicktime/codecs/svq3_residual.o \
	quicktime/codecs/svq3_tables.o \
	quicktime/codecs/yuv2_qt.o \
	quicktime/codecs/yuv9_entries.o \
	quicktime/codecs/yuv9_scaled.o \
	quicktime/codecs/yuv_entries.o \
	quicktime/codecs/yuv_inverse.o \
	quicktime/codecs/yuv_noise.o \
	quicktime/codecs/yvu9.o \
	quicktime/codecs/yvu9_tables.o \
	quicktime/common/atom_container.o \
	quicktime/common/atoms.o \
	quicktime/common/avi.o \
	quicktime/common/fixmath.o \
	quicktime/common/gx_path.o \
	quicktime/common/importer.o \
	quicktime/common/matrix.o \
	quicktime/common/mlz_decoder.o \
	quicktime/common/mpeg.o \
	quicktime/common/mpeg_audio.o \
	quicktime/common/mpeg_detect.o \
	quicktime/common/mpeg_scan.o \
	quicktime/common/mpeg_video.o \
	quicktime/common/mpeg_yuv.o \
	quicktime/common/music_output.o \
	quicktime/common/pixel/converter.o \
	quicktime/common/pixel/dither.o \
	quicktime/common/pixel/dither_noise.o \
	quicktime/common/pixel/yuv.o \
	quicktime/common/pixel/yuv9.o \
	quicktime/common/pixel/yuv_video_range.o \
	quicktime/common/pixel/yvu9_rgb.o \
	quicktime/common/region.o \
	quicktime/common/resource_fork.o \
	quicktime/common/timemap.o \
	quicktime/common/user_data.o \
	quicktime/component/builtin.o \
	quicktime/component/component.o \
	quicktime/component/legacy_manager.o \
	quicktime/component/manager.o \
	quicktime/component/modern_manager.o \
	quicktime/component/negotiation.o \
	quicktime/component/registry.o \
	quicktime/component/typed_components.o \
	quicktime/decoder.o \
	quicktime/display.o \
	quicktime/legacy/avi_import.o \
	quicktime/legacy/controller.o \
	quicktime/legacy/controller_actions.o \
	quicktime/legacy/controller_bar.o \
	quicktime/legacy/controller_component.o \
	quicktime/legacy/controller_events.o \
	quicktime/legacy/data_handler.o \
	quicktime/legacy/data_reference.o \
	quicktime/legacy/fixmath.o \
	quicktime/legacy/geometry.o \
	quicktime/legacy/media.o \
	quicktime/legacy/movie.o \
	quicktime/legacy/movie_file.o \
	quicktime/legacy/music.o \
	quicktime/legacy/output.o \
	quicktime/legacy/picture.o \
	quicktime/legacy/picture_decode.o \
	quicktime/legacy/picture_dib.o \
	quicktime/legacy/picture_draw.o \
	quicktime/legacy/picture_movie.o \
	quicktime/legacy/picture_source.o \
	quicktime/legacy/runtime.o \
	quicktime/legacy/sample_access.o \
	quicktime/legacy/scheduler.o \
	quicktime/legacy/sound.o \
	quicktime/legacy/sound_convert.o \
	quicktime/legacy/sound_device.o \
	quicktime/legacy/sound_ima4.o \
	quicktime/legacy/timebase.o \
	quicktime/legacy/timeline.o \
	quicktime/legacy/track.o \
	quicktime/legacy/video.o \
	quicktime/legacy/video_description.o \
	quicktime/legacy/vr_movie.o \
	quicktime/legacy/vr_tiles.o \
	quicktime/modern/audio_graph.o \
	quicktime/modern/audio_unit.o \
	quicktime/modern/audio_unit_limiter.o \
	quicktime/modern/audio_unit_mixer.o \
	quicktime/modern/audio_unit_output.o \
	quicktime/modern/audio_unit_reverb.o \
	quicktime/modern/avi_import.o \
	quicktime/modern/avi_media.o \
	quicktime/modern/bank_locator.o \
	quicktime/modern/bank_ssai.o \
	quicktime/modern/capabilities.o \
	quicktime/modern/clock.o \
	quicktime/modern/codec_cinepak.o \
	quicktime/modern/codec_formats.o \
	quicktime/modern/codec_matte.o \
	quicktime/modern/codec_rle.o \
	quicktime/modern/codec_rpza.o \
	quicktime/modern/codec_select.o \
	quicktime/modern/codec_sequence.o \
	quicktime/modern/codec_shim.o \
	quicktime/modern/codec_transcode.o \
	quicktime/modern/compositor.o \
	quicktime/modern/controller.o \
	quicktime/modern/controller_actions.o \
	quicktime/modern/controller_badge.o \
	quicktime/modern/controller_bar.o \
	quicktime/modern/controller_chapters.o \
	quicktime/modern/controller_component.o \
	quicktime/modern/controller_events.o \
	quicktime/modern/controller_links.o \
	quicktime/modern/curve_gradient.o \
	quicktime/modern/curve_transfer.o \
	quicktime/modern/datahandler.o \
	quicktime/modern/dls_articulation.o \
	quicktime/modern/dls_collection.o \
	quicktime/modern/dls_device.o \
	quicktime/modern/dls_device_channels.o \
	quicktime/modern/dls_device_source.o \
	quicktime/modern/dls_envelope.o \
	quicktime/modern/dls_instrument.o \
	quicktime/modern/dls_lfo.o \
	quicktime/modern/dls_resource.o \
	quicktime/modern/dls_riff.o \
	quicktime/modern/dls_voice.o \
	quicktime/modern/dls_voice_layer.o \
	quicktime/modern/dls_voice_manager.o \
	quicktime/modern/dls_voice_math.o \
	quicktime/modern/dls_wave.o \
	quicktime/modern/double_rows.o \
	quicktime/modern/edits.o \
	quicktime/modern/edits_edit.o \
	quicktime/modern/effect_alpha_compositor.o \
	quicktime/modern/effect_alpha_gain.o \
	quicktime/modern/effect_blit_noise.o \
	quicktime/modern/effect_brightness.o \
	quicktime/modern/effect_chroma.o \
	quicktime/modern/effect_color_balance.o \
	quicktime/modern/effect_convolve.o \
	quicktime/modern/effect_convolve_cache.o \
	quicktime/modern/effect_curve.o \
	quicktime/modern/effect_dissolve.o \
	quicktime/modern/effect_film_noise.o \
	quicktime/modern/effect_film_noise_marks.o \
	quicktime/modern/effect_fire.o \
	quicktime/modern/effect_gradient_wipe.o \
	quicktime/modern/effect_implode.o \
	quicktime/modern/effect_lens_flare.o \
	quicktime/modern/effect_push.o \
	quicktime/modern/effect_ripple.o \
	quicktime/modern/effect_smpte.o \
	quicktime/modern/effect_solarize.o \
	quicktime/modern/effect_sources.o \
	quicktime/modern/effect_trav_matte.o \
	quicktime/modern/effect_zoom.o \
	quicktime/modern/effects.o \
	quicktime/modern/icm.o \
	quicktime/modern/image_import.o \
	quicktime/modern/indexed.o \
	quicktime/modern/indexed_tables.o \
	quicktime/modern/matte.o \
	quicktime/modern/media.o \
	quicktime/modern/media_input.o \
	quicktime/modern/movie.o \
	quicktime/modern/movie_controller.o \
	quicktime/modern/movie_media.o \
	quicktime/modern/movie_media_actions.o \
	quicktime/modern/movie_media_child.o \
	quicktime/modern/movie_media_elements.o \
	quicktime/modern/movie_media_layout.o \
	quicktime/modern/movie_media_status.o \
	quicktime/modern/movie_media_time.o \
	quicktime/modern/mpeg_import.o \
	quicktime/modern/mpeg_media.o \
	quicktime/modern/music.o \
	quicktime/modern/music_gm.o \
	quicktime/modern/music_synth.o \
	quicktime/modern/music_tune.o \
	quicktime/modern/reference_movie.o \
	quicktime/modern/runtime.o \
	quicktime/modern/samples.o \
	quicktime/modern/shape_clip.o \
	quicktime/modern/shape_fill.o \
	quicktime/modern/shape_raster.o \
	quicktime/modern/shape_span16.o \
	quicktime/modern/shape_span8.o \
	quicktime/modern/shape_stroke.o \
	quicktime/modern/smpte_wipes_bars.o \
	quicktime/modern/smpte_wipes_clock.o \
	quicktime/modern/smpte_wipes_iris.o \
	quicktime/modern/smpte_wipes_math.o \
	quicktime/modern/smpte_wipes_matrix.o \
	quicktime/modern/smpte_wipes_spiral.o \
	quicktime/modern/soft_synth5.o \
	quicktime/modern/soft_synth5_bank.o \
	quicktime/modern/soft_synth5_live.o \
	quicktime/modern/soft_synth5_renderer.o \
	quicktime/modern/soft_synth5_reverb.o \
	quicktime/modern/soft_synth_device.o \
	quicktime/modern/soft_synth_stream.o \
	quicktime/modern/sound.o \
	quicktime/modern/sound_convert.o \
	quicktime/modern/sound_filter.o \
	quicktime/modern/sound_mace.o \
	quicktime/modern/sound_mace_tables.o \
	quicktime/modern/sound_mp3.o \
	quicktime/modern/sound_mp3_bits.o \
	quicktime/modern/sound_mp3_conceal.o \
	quicktime/modern/sound_mp3_frame.o \
	quicktime/modern/sound_mp3_huffman_tables.o \
	quicktime/modern/sound_mp3_hybrid.o \
	quicktime/modern/sound_mp3_layer.o \
	quicktime/modern/sound_mp3_sideinfo.o \
	quicktime/modern/sound_mp3_spectrum.o \
	quicktime/modern/sound_mp3_stereo.o \
	quicktime/modern/sound_mp3_stream.o \
	quicktime/modern/sound_mp3_synth.o \
	quicktime/modern/sound_mp3_tables.o \
	quicktime/modern/sound_output.o \
	quicktime/modern/sound_purevoice.o \
	quicktime/modern/sound_purevoice_erasure.o \
	quicktime/modern/sound_purevoice_filters.o \
	quicktime/modern/sound_purevoice_frame.o \
	quicktime/modern/sound_purevoice_lsp.o \
	quicktime/modern/sound_purevoice_lsptables.o \
	quicktime/modern/sound_purevoice_synth.o \
	quicktime/modern/sound_purevoice_tables.o \
	quicktime/modern/sound_qdm2.o \
	quicktime/modern/sound_qdm2_bits.o \
	quicktime/modern/sound_qdm2_coding.o \
	quicktime/modern/sound_qdm2_decoder.o \
	quicktime/modern/sound_qdm2_fft.o \
	quicktime/modern/sound_qdm2_harmonic.o \
	quicktime/modern/sound_qdm2_huffman.o \
	quicktime/modern/sound_qdm2_levels.o \
	quicktime/modern/sound_qdm2_noise.o \
	quicktime/modern/sound_qdm2_subband.o \
	quicktime/modern/sound_qdm2_superblock.o \
	quicktime/modern/sound_qdm2_synth.o \
	quicktime/modern/sound_qdm2_tables.o \
	quicktime/modern/sound_qdm2_tones.o \
	quicktime/modern/sound_qdmc.o \
	quicktime/modern/sound_qdmc_events.o \
	quicktime/modern/sound_qdmc_fft.o \
	quicktime/modern/sound_qdmc_huffman.o \
	quicktime/modern/sound_qdmc_synth.o \
	quicktime/modern/sound_qdmc_tables.o \
	quicktime/modern/sound_rate.o \
	quicktime/modern/sound_spectrum.o \
	quicktime/modern/sound_spectrum_tables.o \
	quicktime/modern/sound_tone.o \
	quicktime/modern/sprite.o \
	quicktime/modern/sprite_coverage.o \
	quicktime/modern/sprite_events.o \
	quicktime/modern/sprite_samples.o \
	quicktime/modern/sprite_world.o \
	quicktime/modern/synth_data.o \
	quicktime/modern/synth_engine.o \
	quicktime/modern/synth_instrument.o \
	quicktime/modern/synth_math.o \
	quicktime/modern/synth_mixer.o \
	quicktime/modern/synth_modulation.o \
	quicktime/modern/synth_output.o \
	quicktime/modern/synth_parts.o \
	quicktime/modern/synth_renderer.o \
	quicktime/modern/synth_scheduler.o \
	quicktime/modern/synth_voices.o \
	quicktime/modern/synth_wave.o \
	quicktime/modern/text.o \
	quicktime/modern/text_edit.o \
	quicktime/modern/text_find.o \
	quicktime/modern/text_layout.o \
	quicktime/modern/text_links.o \
	quicktime/modern/text_picture.o \
	quicktime/modern/text_sample.o \
	quicktime/modern/text_scroll.o \
	quicktime/modern/timebase.o \
	quicktime/modern/timecode.o \
	quicktime/modern/track.o \
	quicktime/modern/transfer.o \
	quicktime/modern/tween.o \
	quicktime/modern/tween_core.o \
	quicktime/modern/tween_path.o \
	quicktime/modern/tween_polygon.o \
	quicktime/modern/tween_region.o \
	quicktime/modern/tween_types.o \
	quicktime/modern/video.o \
	quicktime/modern/video_effect.o \
	quicktime/modern/video_queue.o \
	quicktime/modern/video_task.o \
	quicktime/modern/vr_controller.o \
	quicktime/modern/vr_handler.o \
	quicktime/modern/vr_hotspots.o \
	quicktime/modern/vr_source.o \
	quicktime/modern/vr_support.o \
	quicktime/modern/vr_tiles.o \
	quicktime/modern/wired_actions_movie.o \
	quicktime/modern/wired_actions_movie_media.o \
	quicktime/modern/wired_actions_music.o \
	quicktime/modern/wired_actions_sprite.o \
	quicktime/modern/wired_actions_system.o \
	quicktime/modern/wired_actions_text.o \
	quicktime/modern/wired_actions_track.o \
	quicktime/modern/wired_actions_vr.o \
	quicktime/modern/wired_engine.o \
	quicktime/modern/wired_events.o \
	quicktime/modern/wired_expression.o \
	quicktime/modern/wired_numbers.o \
	quicktime/modern/wired_operands.o \
	quicktime/modern/wired_operands_movie.o \
	quicktime/modern/wired_operands_sprite.o \
	quicktime/modern/wired_operands_text.o \
	quicktime/modern/wired_operands_track.o \
	quicktime/modern/wired_operands_typed.o \
	quicktime/modern/wired_operands_vr.o \
	quicktime/modern/wired_params.o \
	quicktime/modern/wired_register.o \
	quicktime/modern/wired_sprite_matrix.o \
	quicktime/modern/wired_targets.o \
	quicktime/modern/wired_types.o \
	quicktime/resources.o \
	quicktime/runtime.o \
	quicktime/vr/bar.o \
	quicktime/vr/bar_art.o \
	quicktime/vr/cubic.o \
	quicktime/vr/cubic_camera.o \
	quicktime/vr/cubic_clip.o \
	quicktime/vr/cubic_edges.o \
	quicktime/vr/cubic_faces.o \
	quicktime/vr/cubic_math.o \
	quicktime/vr/cubic_scan.o \
	quicktime/vr/cubic_span.o \
	quicktime/vr/cursors.o \
	quicktime/vr/host_cursor.o \
	quicktime/vr/hotspots.o \
	quicktime/vr/input.o \
	quicktime/vr/input_object.o \
	quicktime/vr/legacy.o \
	quicktime/vr/legacy_blit.o \
	quicktime/vr/legacy_cache.o \
	quicktime/vr/legacy_movie.o \
	quicktime/vr/legacy_navigation.o \
	quicktime/vr/legacy_object.o \
	quicktime/vr/legacy_palette.o \
	quicktime/vr/legacy_panorama.o \
	quicktime/vr/legacy_player.o \
	quicktime/vr/legacy_renderer.o \
	quicktime/vr/nodes.o \
	quicktime/vr/numerics.o \
	quicktime/vr/object.o \
	quicktime/vr/overlay.o \
	quicktime/vr/panorama.o \
	quicktime/vr/panorama_model.o \
	quicktime/vr/player.o \
	quicktime/vr/player_events.o \
	quicktime/vr/player_object.o \
	quicktime/vr/player_settings.o \
	quicktime/vr/player_vr2.o \
	quicktime/vr/source.o \
	quicktime/vr/tiles.o \
	quicktime/vr/warp.o \
	quicktime/vr/warp_column.o \
	quicktime/vr/warp_kernels.o \
	quicktime/vr/warp_quad.o \
	quicktime/vr/world.o \
	quicktime/vr/world_shared.o \
	quicktime/vr/world_vr1.o \
	quicktime/vr/world_vr2.o

# The code of the QuickTime VR views and warps does arithmetic that has to give the same last bit on every compiler: no fused multiply and add
$(MODULE)/quicktime/vr/%.o: CXXFLAGS += -ffp-contract=off

# The audio units, the synthesizers, the filters and the ripple effect work in doubles that the original rounds before each sum: no fused multiply and add there either
$(MODULE)/quicktime/modern/audio_unit_limiter.o: CXXFLAGS += -ffp-contract=off
$(MODULE)/quicktime/modern/audio_unit_reverb.o: CXXFLAGS += -ffp-contract=off
$(MODULE)/quicktime/modern/dls_envelope.o: CXXFLAGS += -ffp-contract=off
$(MODULE)/quicktime/modern/dls_lfo.o: CXXFLAGS += -ffp-contract=off
$(MODULE)/quicktime/modern/dls_voice.o: CXXFLAGS += -ffp-contract=off
$(MODULE)/quicktime/modern/dls_voice_layer.o: CXXFLAGS += -ffp-contract=off
$(MODULE)/quicktime/modern/dls_voice_manager.o: CXXFLAGS += -ffp-contract=off
$(MODULE)/quicktime/modern/dls_voice_math.o: CXXFLAGS += -ffp-contract=off
$(MODULE)/quicktime/modern/effect_ripple.o: CXXFLAGS += -ffp-contract=off
$(MODULE)/quicktime/modern/soft_synth5.o: CXXFLAGS += -ffp-contract=off
$(MODULE)/quicktime/modern/sound_filter.o: CXXFLAGS += -ffp-contract=off
$(MODULE)/quicktime/modern/sound_qdm2_fft.o: CXXFLAGS += -ffp-contract=off
$(MODULE)/quicktime/modern/sound_tone.o: CXXFLAGS += -ffp-contract=off

ifdef USE_BINK
MODULE_OBJS += \
	bink_decoder.o \
	bink2_decoder.o
endif

ifdef USE_COKTEL_DECODER
MODULE_OBJS += \
	coktel_decoder.o
endif


ifdef USE_HNM
MODULE_OBJS += \
	hnm_decoder.o
endif

ifdef USE_THEORADEC
MODULE_OBJS += \
	theora_decoder.o
endif

ifdef USE_VPX
MODULE_OBJS += \
	mkv_decoder.o \
	mkv/mkvparser.o
endif

# Include common rules
include $(srcdir)/rules.mk
