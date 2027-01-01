include ../../Makefile.include EDGE264MVC-VERSION ../../download-files.include
DEPS = ../../Makefile.include Makefile EDGE264MVC-VERSION ../../download-files.include

# Explicit -march: the NDK triple already selects the target, x86 needs a baseline
# for the runtime dispatched variants
ifeq ($(CPU),x86_64)
  EDGE264MVC_VARIANTS = x86-64-v2,x86-64-v3
  EDGE264MVC_ARCH = -march=x86-64
else ifeq ($(CPU),aarch64)
  EDGE264MVC_VARIANTS =
  EDGE264MVC_ARCH = -march=armv8-a+simd
endif

ifeq ($(OS),android)
  # aligned_alloc is only declared from API 28, memalign is available on all levels.
  # malloc.h fixes the feature macros when included first, so define _GNU_SOURCE
  EDGE264MVC_ARCH += -D_GNU_SOURCE -include malloc.h -Daligned_alloc=memalign -Wno-initializer-overrides
endif

MAKE_ARGS = BUILDTEST=no V=no OS=$(OS) STATIC=yes PREFIX=$(PREFIX) \
            CC="$(CC)" AR="$(AR)" CFLAGS="$(CFLAGS) $(EDGE264MVC_ARCH)" \
            VARIANTS=$(EDGE264MVC_VARIANTS)

LIBDYLIB=$(PLATFORM)/$(BYPRODUCT)

all: .installed-$(PLATFORM)

.extracted-$(PLATFORM): $(DEPS) | $(TARBALLS_LOCATION)/$(ARCHIVE).$(HASH_TYPE)
	rm -rf $(PLATFORM)/*; mkdir -p $(PLATFORM)
	cd $(PLATFORM); $(ARCHIVE_TOOL) $(ARCHIVE_TOOL_FLAGS) $(TARBALLS_LOCATION)/$(ARCHIVE)
	touch $@

$(LIBDYLIB): .extracted-$(PLATFORM)
	$(MAKE) -C $(PLATFORM) $(MAKE_ARGS)

.installed-$(PLATFORM): $(LIBDYLIB)
	$(MAKE) -C $(PLATFORM) $(MAKE_ARGS) install
	touch $@

clean:
	$(MAKE) -C $(PLATFORM) $(MAKE_ARGS) clean
	rm -f .installed-$(PLATFORM) .extracted-$(PLATFORM)

distclean::
	rm -rf $(PLATFORM) .installed-$(PLATFORM) .extracted-$(PLATFORM)
