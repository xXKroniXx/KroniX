# KroniX Engine — lista źródeł i flag dla skryptów budujących gry.
# Użycie w build.sh gry:   KX_ROOT=../engine; . "$KX_ROOT/kx_sources.sh"
KX_SRC="$KX_ROOT/core/kx_core.c $KX_ROOT/core/kx_prof.c $KX_ROOT/core/kx_jobs.c $KX_ROOT/core/kx_coll.c $KX_ROOT/core/kx_nav.c $KX_ROOT/core/kx_level.c $KX_ROOT/core/kx_elev.c $KX_ROOT/core/kx_rail.c $KX_ROOT/core/kx_stage.c $KX_ROOT/phys/kx_phys.c $KX_ROOT/phys/kx_drive.c $KX_ROOT/phys/kx_rope.c $KX_ROOT/phys/kx_bullet.c $KX_ROOT/gfx/glapi.c $KX_ROOT/gfx/mesh.c $KX_ROOT/gfx/render.c $KX_ROOT/gfx/ui2d.c $KX_ROOT/gfx/kx_ui.c $KX_ROOT/gfx/font_data.c $KX_ROOT/gfx/kx_proc.c $KX_ROOT/gfx/kx_stream.c $KX_ROOT/gfx/kx_world.c $KX_ROOT/gfx/kx_pop.c $KX_ROOT/gfx/kx_house.c $KX_ROOT/gfx/kx_batch.c $KX_ROOT/gfx/kx_neon.c $KX_ROOT/gfx/kx_road.c $KX_ROOT/gfx/kx_walk.c $KX_ROOT/gfx/kx_path.c $KX_ROOT/gfx/kx_hedge.c $KX_ROOT/gfx/kx_ship.c $KX_ROOT/gfx/kx_plan.c $KX_ROOT/gfx/kx_img.c $KX_ROOT/gfx/kx_bc.c $KX_ROOT/gfx/kx_weather.c $KX_ROOT/gfx/kx_director.c $KX_ROOT/gfx/kx_minimap.c $KX_ROOT/gfx/kx_trail.c $KX_ROOT/gfx/kx_leaf.c $KX_ROOT/gfx/kx_water.c $KX_ROOT/gfx/kx_ray.c $KX_ROOT/gfx/kx_wear.c $KX_ROOT/anim/kx_anim.c $KX_ROOT/anim/kx_hands.c $KX_ROOT/anim/kx_skel.c $KX_ROOT/anim/kx_board.c $KX_ROOT/anim/kx_head.c $KX_ROOT/anim/kx_face.c $KX_ROOT/anim/kx_ragdoll.c $KX_ROOT/audio/kx_audio.c $KX_ROOT/audio/kx_motor.c"
KX_INC="-I$KX_ROOT -I$KX_ROOT/core -I$KX_ROOT/phys -I$KX_ROOT/gfx -I$KX_ROOT/anim -I$KX_ROOT/audio"
KX_PAK="$KX_ROOT/core/kx_pak.c" # opcjonalnie: zasoby z build/assets.pak
KX_PLAT_LINUX="$KX_ROOT/platform/headless.c"
KX_PLAT_WIN="$KX_ROOT/platform/win32.c"
KX_LIBS_WIN="-lopengl32 -lgdi32 -lwinmm -luser32"
KX_PLAT_MAC="$KX_ROOT/platform/macos.c" # bez bibliotek przy łączeniu: Cocoa i OpenGL ładują się przy starcie
