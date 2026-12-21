.PHONY: all clean package-tm cfw-m33-420 cfw-m33-421

PY = $(shell which python3)
PSPDEV = $(shell psp-config --pspdev-path)
BUILDTOOLS = $(PSPDEV)/share/psp-cfw-sdk/build-tools
RESOURCE_DIR = tmp
LIBS_DIR = $(RESOURCE_DIR)/LIBS
TM_FLASH_DIR = $(RESOURCE_DIR)/TM
LIBS_ARCHIVE = $(RESOURCE_DIR)/LIBS.zip
LIBS_URL = https://github.com/pspdev/psp-dynamic-libraries/releases/download/latest/LIBS.zip
PRO_TM_URL = https://github.com/psp-arkfive/pro-d/releases/download/latest/pro-d.zip
LME_TM_URL = https://github.com/psp-arkfive/lme-3/releases/download/latest/lme-3.zip
TNV_TM_URL = https://github.com/psp-arkfive/tn-v2/releases/download/latest/tn-v2.zip
ARK150_DIR = $(RESOURCE_DIR)/ARK150
ARK150_ARCHIVE = $(RESOURCE_DIR)/ARK-150.zip
ARK150_URL = https://github.com/psp-arkfive/ark-150/releases/download/latest/ARK-150.zip
ARK5_ARCHIVE = $(RESOURCE_DIR)/ARK-5.zip
ARK5_URL = https://github.com/PSP-Arkfive/ARK-5/releases/download/latest/ARK-5.zip
M33_DIR = $(RESOURCE_DIR)/M33
M33_ARCHIVE = $(RESOURCE_DIR)/M33-7.zip
M33_URL = https://github.com/PSP-Arkfive/M33-7/releases/download/latest/M33-7.zip
M33_FIRMWARES = 401 401TT 420 421 500 550 570 502TT 555TT
CUSTOMIPL_DIR = $(RESOURCE_DIR)/CustomIPL
CUSTOMIPL_ARCHIVE = $(RESOURCE_DIR)/CustomIPL.zip
CUSTOMIPL_URL = https://github.com/PSP-Arkfive/CustomIPL/releases/download/latest/CustomIPL.zip

all: copy-dist

copy-dist: tmctrl tmvita cfw-psp cfw-vpsp installer

installer:
	mkdir $(RESOURCE_DIR) || true
	mkdir $(TM_FLASH_DIR) || true
	curl --fail --location --silent --show-error "$(LIBS_URL)" -o "$(LIBS_ARCHIVE)"
	curl --fail --location --silent --show-error "$(PRO_TM_URL)" -o "$(TM_FLASH_DIR)/PRO-D.zip"
	curl --fail --location --silent --show-error "$(LME_TM_URL)" -o "$(TM_FLASH_DIR)/LME-3.zip"
	curl --fail --location --silent --show-error "$(TNV_TM_URL)" -o "$(TM_FLASH_DIR)/TN-V2.zip"
	curl --fail --location --silent --show-error "$(ARK150_URL)" -o "$(ARK150_ARCHIVE)"
	curl --fail --location --silent --show-error "$(ARK5_URL)" -o "$(ARK5_ARCHIVE)"
	curl --fail --location --silent --show-error "$(CUSTOMIPL_URL)" -o "$(CUSTOMIPL_ARCHIVE)"
	curl --fail --location --silent --show-error "$(M33_URL)" -o "$(M33_ARCHIVE)"
	unzip -o "$(LIBS_ARCHIVE)" -d "$(LIBS_DIR)"
	unzip -o "$(TM_FLASH_DIR)/PRO-D.zip" -d "$(TM_FLASH_DIR)"
	unzip -o "$(TM_FLASH_DIR)/LME-3.zip" -d "$(TM_FLASH_DIR)"
	unzip -o "$(TM_FLASH_DIR)/TN-V2.zip" -d "$(TM_FLASH_DIR)"
	unzip -o "$(ARK150_ARCHIVE)" FLASH150.ARK LANG150.ARK -d "$(ARK150_DIR)"
	unzip -o "$(M33_ARCHIVE)" FLASH500.M33 FLASH550.M33 FLASH570.M33 FLASH502TT.M33 FLASH555TT.M33 FLASH401.M33 FLASH401TT.M33 FLASH420.M33 FLASH421.M33 -d "$(M33_DIR)"
	unzip -o "$(ARK5_ARCHIVE)" FLASH0.ARK -d "$(RESOURCE_DIR)"
	unzip -o "$(CUSTOMIPL_ARCHIVE)" "CustomIPL/CIPL401.M33" "CustomIPL/CIPL401TT.M33" "CustomIPL/CIPL420.M33" "CustomIPL/CIPL421.M33" "CustomIPL/CIPL620.PRO" "CustomIPL/CIPL620.LME" "CustomIPL/CIPL639.PRO" "CustomIPL/CIPL639.LME" "CustomIPL/CIPL500.M33" "CustomIPL/CIPL550.M33" "CustomIPL/CIPL570.M33" "CustomIPL/CIPL502TT.M33" "CustomIPL/CIPL555TT.M33" -d "$(RESOURCE_DIR)"
	$(MAKE) -C Type6Decrypt
	$(MAKE) -C Installer

tmctrl:
	$(MAKE) -C TimeMachineControl

tmvita:
	$(MAKE) -C TimeMachineControlVita

cfw-psp:
	$(MAKE) -C CFW/PSP/ARK/150/Reboot150
	$(MAKE) -C CFW/PSP/ARK/150/TimeMachine150
	$(MAKE) -C CFW/PSP/ARK/661DC/Reboot/rebootex
	$(MAKE) -C CFW/PSP/ARK/661DC/Reboot
	$(MAKE) -C CFW/PSP/ARK/661DC/TimeMachineHelper
	$(MAKE) -C CFW/PSP/ARK/660TT/Rebootex
	$(MAKE) -C CFW/PSP/ARK/660TT/Reboot
	$(MAKE) -C CFW/PSP/ARK/660TT/TimeMachineHelper
	@set -e; for cfw in PRO LME; do \
		for fw in 620 639 661; do \
			dir="CFW/PSP/$$cfw/$$fw"; \
			$(MAKE) -C "$$dir/Rebootex"; \
			$(MAKE) -C "$$dir/Reboot"; \
			$(MAKE) -C "$$dir/TimeMachineHelper"; \
		done; \
	done
	@set -e; for fw in $(M33_FIRMWARES); do \
		$(MAKE) -C "CFW/PSP/M33/$$fw/Rebootex"; \
		$(MAKE) -C "CFW/PSP/M33/$$fw/Reboot"; \
		$(MAKE) -C "CFW/PSP/M33/$$fw/TimeMachineHelper"; \
	done

cfw-m33-420:
	$(MAKE) -C CFW/PSP/M33/420/Rebootex
	$(MAKE) -C CFW/PSP/M33/420/Reboot
	$(MAKE) -C CFW/PSP/M33/420/TimeMachineHelper

cfw-m33-421:
	$(MAKE) -C CFW/PSP/M33/421/Rebootex
	$(MAKE) -C CFW/PSP/M33/421/Reboot
	$(MAKE) -C CFW/PSP/M33/421/TimeMachineHelper

cfw-vpsp:
	$(MAKE) -C CFW/vPSP/ARK/Rebootex
	$(MAKE) -C CFW/vPSP/ARK/Reboot
	$(MAKE) -C CFW/vPSP/EPI/Rebootex
	$(MAKE) -C CFW/vPSP/EPI/Reboot
	$(MAKE) -C CFW/vPSP/TNV/Rebootex
	$(MAKE) -C CFW/vPSP/TNV/Reboot
	$(MAKE) -C CFW/vPSP/TNV/TimeMachineHelper

copy-dist:
	mkdir -p dist/TM
	mkdir -p dist/TM/DCARK/150
	mkdir -p dist/TM/660TTARK
	mkdir -p dist/TM/V661EPI
	mkdir -p dist/TM/V661ARK
	mkdir -p dist/TM/V661TN
	mkdir -p dist/TimeMachine/
	cp TimeMachineControl/tmctrl.prx dist/TM/
	cp TimeMachineControlVita/tmvita.prx dist/TM/
	cp CFW/PSP/ARK/661DC/TimeMachineHelper/tmhlpr.prx dist/TM/DCARK/
	cp CFW/PSP/ARK/661DC/Reboot/reboot.prx dist/TM/DCARK/
	cp CFW/PSP/ARK/660TT/Reboot/reboot.prx CFW/PSP/ARK/660TT/TimeMachineHelper/tmhlpr.prx dist/TM/660TTARK/
	cp CFW/PSP/ARK/150/Reboot150/reboot150.prx dist/TM/DCARK/150/
	cp CFW/PSP/ARK/150/TimeMachine150/tmctrl150.prx dist/TM/DCARK/150/
	@set -e; for cfw in PRO LME; do for fw in 620 639 661; do \
		mkdir -p "dist/TM/$$fw$$cfw"; \
		cp "CFW/PSP/$$cfw/$$fw/Reboot/reboot.prx" \
		   "CFW/PSP/$$cfw/$$fw/TimeMachineHelper/tmhlpr.prx" "dist/TM/$$fw$$cfw/"; \
	done; done
	@set -e; for fw in $(M33_FIRMWARES); do \
		mkdir -p "dist/TM/$${fw}M33"; \
		cp "CFW/PSP/M33/$$fw/Reboot/reboot.prx" \
		   "CFW/PSP/M33/$$fw/TimeMachineHelper/tmhlpr.prx" "dist/TM/$${fw}M33/"; \
	done
	cp CFW/vPSP/ARK/Reboot/reboot.prx dist/TM/V661ARK/
	cp CFW/vPSP/EPI/Reboot/reboot.prx dist/TM/V661EPI/
	cp CFW/vPSP/TNV/Reboot/reboot.prx dist/TM/V661TN/
	cp CFW/vPSP/TNV/TimeMachineHelper/tmhlpr.prx dist/TM/V661TN/
	$(MAKE) package-tm
	cp Installer/EBOOT.PBP dist/TM.PKG dist/TimeMachine/
	cp Type6Decrypt/tmtype6decrypt.prx dist/TimeMachine/
	cp $(LIBS_DIR)/pspdecrypt.prx dist/TimeMachine/
	cp $(LIBS_DIR)/vlf.prx dist/TimeMachine/
	cp $(LIBS_DIR)/intraFont-vlf.prx dist/TimeMachine/
	cp $(LIBS_DIR)/libpsardumper.prx dist/TimeMachine/
	cp $(LIBS_DIR)/usbdevice.prx dist/TimeMachine/
	cp $(TM_FLASH_DIR)/FLASH620.PRO $(TM_FLASH_DIR)/FLASH639.PRO $(TM_FLASH_DIR)/FLASH661.PRO dist/TimeMachine/
	cp $(TM_FLASH_DIR)/FLASH620.LME $(TM_FLASH_DIR)/FLASH639.LME $(TM_FLASH_DIR)/FLASH661.LME dist/TimeMachine/
	cp $(TM_FLASH_DIR)/FLASH0.TN dist/TimeMachine/
	cp $(ARK150_DIR)/FLASH150.ARK $(ARK150_DIR)/LANG150.ARK dist/TimeMachine/
	cp $(RESOURCE_DIR)/FLASH0.ARK dist/TimeMachine/
	cp $(CUSTOMIPL_DIR)/CIPL401.M33 $(CUSTOMIPL_DIR)/CIPL401TT.M33 $(CUSTOMIPL_DIR)/CIPL420.M33 $(CUSTOMIPL_DIR)/CIPL421.M33 dist/TimeMachine/
	cp $(CUSTOMIPL_DIR)/CIPL620.PRO $(CUSTOMIPL_DIR)/CIPL620.LME $(CUSTOMIPL_DIR)/CIPL639.PRO $(CUSTOMIPL_DIR)/CIPL639.LME dist/TimeMachine/
	cp $(CUSTOMIPL_DIR)/CIPL500.M33 $(CUSTOMIPL_DIR)/CIPL550.M33 $(CUSTOMIPL_DIR)/CIPL570.M33 $(CUSTOMIPL_DIR)/CIPL502TT.M33 $(CUSTOMIPL_DIR)/CIPL555TT.M33 dist/TimeMachine/
	cp $(M33_DIR)/FLASH401.M33 $(M33_DIR)/FLASH401TT.M33 $(M33_DIR)/FLASH420.M33 $(M33_DIR)/FLASH421.M33 $(M33_DIR)/FLASH500.M33 $(M33_DIR)/FLASH550.M33 $(M33_DIR)/FLASH570.M33 $(M33_DIR)/FLASH502TT.M33 $(M33_DIR)/FLASH555TT.M33 dist/TimeMachine/

package-tm:
	$(PY) $(BUILDTOOLS)/pack/pack.py -p dist/TM.PKG package.txt -s

clean:
	$(MAKE) -C Type6Decrypt clean
	$(MAKE) -C Installer clean
	$(MAKE) -C TimeMachineControl clean
	$(MAKE) -C TimeMachineControlVita clean
	$(MAKE) -C CFW/PSP/ARK/150/Reboot150 clean
	$(MAKE) -C CFW/PSP/ARK/150/TimeMachine150 clean
	$(MAKE) -C CFW/PSP/ARK/661DC/TimeMachineHelper clean
	$(MAKE) -C CFW/PSP/ARK/660TT/Rebootex clean
	$(MAKE) -C CFW/PSP/ARK/660TT/Reboot clean
	$(MAKE) -C CFW/PSP/ARK/660TT/TimeMachineHelper clean
	$(MAKE) -C CFW/PSP/ARK/661DC/Reboot/rebootex clean
	$(MAKE) -C CFW/PSP/ARK/661DC/Reboot clean
	$(MAKE) -C CFW/PSP/PRO/661/Rebootex clean
	$(MAKE) -C CFW/PSP/PRO/661/Reboot clean
	$(MAKE) -C CFW/PSP/PRO/661/TimeMachineHelper clean
	$(MAKE) -C CFW/PSP/LME/661/Rebootex clean
	$(MAKE) -C CFW/PSP/LME/661/Reboot clean
	$(MAKE) -C CFW/PSP/LME/661/TimeMachineHelper clean
	@set -e; for cfw in PRO LME; do for fw in 620 639; do \
		$(MAKE) -C "CFW/PSP/$$cfw/$$fw/Rebootex" clean; \
		$(MAKE) -C "CFW/PSP/$$cfw/$$fw/Reboot" clean; \
		$(MAKE) -C "CFW/PSP/$$cfw/$$fw/TimeMachineHelper" clean; \
	done; done
	@set -e; for fw in $(M33_FIRMWARES); do \
		$(MAKE) -C "CFW/PSP/M33/$$fw/Rebootex" clean; \
		$(MAKE) -C "CFW/PSP/M33/$$fw/Reboot" clean; \
		$(MAKE) -C "CFW/PSP/M33/$$fw/TimeMachineHelper" clean; \
	done
	$(MAKE) -C CFW/vPSP/ARK/Reboot clean
	$(MAKE) -C CFW/vPSP/ARK/Rebootex clean
	$(MAKE) -C CFW/vPSP/EPI/Reboot clean
	$(MAKE) -C CFW/vPSP/EPI/Rebootex clean
	$(MAKE) -C CFW/vPSP/TNV/Rebootex clean
	$(MAKE) -C CFW/vPSP/TNV/Reboot clean
	$(MAKE) -C CFW/vPSP/TNV/TimeMachineHelper clean
	rm -rf dist
	rm -rf $(RESOURCE_DIR)
