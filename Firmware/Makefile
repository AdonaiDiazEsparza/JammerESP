CLI       ?= arduino-cli
FQBN      ?= esp32:esp32:esp32:UploadSpeed=921600,PartitionScheme=huge_app
PORT      ?= /dev/ttyUSB0
BAUD      ?= 115200

SKETCH    := $(CURDIR)
BUILD_DIR := $(CURDIR)/build

# DeautherApp defines ieee80211_raw_frame_sanity_check() to let deauth frames
# reach esp_wifi_80211_tx(). This flag makes the linker prefer that definition
# over the copy inside libnet80211.a.
LINK_FLAGS ?= -Wl,--allow-multiple-definition

.PHONY: setup core libs compile upload monitor clean

setup: core libs

all: compile upload

core:
	$(CLI) core update-index
	$(CLI) core install esp32:esp32

libs:
	$(CLI) lib install "RF24"
	$(CLI) lib install "Adafruit GFX Library"
	$(CLI) lib install "Adafruit SSD1306"
	$(CLI) lib install "Adafruit BusIO"
	$(CLI) lib install "Button2"

compile:
	$(CLI) compile \
		--fqbn $(FQBN) \
		--build-property "compiler.c.elf.extra_flags=$(LINK_FLAGS)" \
		--build-path $(BUILD_DIR) \
		$(SKETCH)

upload: 
	$(CLI) upload \
		--fqbn $(FQBN) \
		--port $(PORT) \
		--input-dir $(BUILD_DIR) \
		$(SKETCH)

monitor:
	$(CLI) monitor -p $(PORT) -c baudrate=$(BAUD)

clean:
	rm -rf $(BUILD_DIR)
