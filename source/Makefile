CCV=arm-vita-eabi-gcc
FLAGS=-O3 -fno-strict-aliasing -fwrapv -ffp-contract=off -DRBO_LIBRARY -DRBO_MOVIE_LAYER1 -DGUEST_MB=256 -ffunction-sections -fdata-sections -Icore
LIBS=-lm -lSceDisplay_stub -lSceCtrl_stub -lSceTouch_stub -lSceSysmem_stub -lScePower_stub -lSceAudio_stub -lSceKernelThreadMgr_stub -lSceProcessmgr_stub -lSceIofilemgr_stub
LIBS+=-lSceGxm_stub
OBJS=runner.o $(patsubst %,core/%.o,cpu hle win dx d3d dshow plm_impl movie_audio sched pe hooks)
OBJS+=v2/vita2d.o v2/vita2d_draw.o v2/vita2d_texture.o v2/utils.o $(wildcard v2/*_gxp.o)

-include native/units.mk
OBJS+=$(UNITS)
all: RBO-Vita.vpk
ifeq ($(strip $(UNITS)),)
RBO-Vita.vpk: missing-blocks
.PHONY: missing-blocks
missing-blocks:
	@echo "Run prepare.py and translate.py before building" && false
endif
native/%.o: native/%.c blocks.h native/ops.h core/cpu.h fast_ops.h pose.h sprite_fast.h native_memory.h
	$(CCV) -O2 -mtune=cortex-a9 -fno-strict-aliasing -ffp-contract=off -fwrapv -DGUEST_MB=256 -I. -Icore -c $< -o $@
core/hle.o: load_buffer.h archive_cache.h
core/hooks.o: affine.h crowd_sort.h crowd_project.h
core/cpu.o: dispatch.h blocks.h
runner.o: log_queue.h rest.h player_job.h shortcuts.h platform.h padmap.h diagnostics.h skillbar.h touchbar.h skills.def
core/dshow.o: movie_queue.h movie_blit.h
runner.o: movie_blit.h
core/d3d.o: gxm_draw.h strip.h skillbar.h skills.def v2/vita2d.h
%.o: %.c $(wildcard core/*.h)
	$(CCV) $(FLAGS) -mtune=cortex-a9 -DRBO_NATIVE -c $< -o $@
rbo.elf: $(OBJS)
	$(CCV) -Wl,-q,--gc-sections -o $@ $^ $(LIBS)
	arm-vita-eabi-size $@
eboot.bin: rbo.elf
	vita-elf-create $< rbo.velf
	vita-make-fself -s -c rbo.velf $@
param.sfo: Makefile
	vita-mksfoex -s TITLE_ID=RBOEX3001 -s APP_VER=01.02 -d ATTRIBUTE2=12 "RBO - Vita" $@
RBO-Vita.vpk: eboot.bin param.sfo labels.bgra guide.bgra skills.bgra icon0.png pic0.png splash.rgba CREDITS.txt plmpeg-LICENSE.txt livearea/template.xml livearea/bg.png livearea/startup.png
	vita-pack-vpk -s param.sfo -b eboot.bin -a labels.bgra=labels.bgra -a guide.bgra=guide.bgra -a skills.bgra=skills.bgra -a v2/LICENSE.txt=vita2d-LICENSE.txt -a icon0.png=sce_sys/icon0.png -a pic0.png=sce_sys/pic0.png -a splash.rgba=splash.rgba -a CREDITS.txt=CREDITS.txt -a plmpeg-LICENSE.txt=plmpeg-LICENSE.txt -a livearea/template.xml=sce_sys/livearea/contents/template.xml -a livearea/bg.png=sce_sys/livearea/contents/bg.png -a livearea/startup.png=sce_sys/livearea/contents/startup.png $@
smoke: runner.c $(wildcard core/*.c)
	$(CC) $(FLAGS) -Wl,--gc-sections $^ -lm -o $@
