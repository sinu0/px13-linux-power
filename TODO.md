# TODO

- [x] Fix the NVPCF filter for the structure layouts of NVIDIA 615 and 620
- [x] Install the fixed daemon and filter (`sudo ./install.sh`), then run `scripts/doctor.sh`
- [x] Measure GPU power under load in the 120W profile on NVIDIA 620 (106 W with CPU PPT 45/55/65 W, 113 W with 12/18/24 W)
- [x] Check on battery, booted with RTD3 enabled, that the dGPU sleeps while the ROG Control Center window is open (asleep 173 of 179 s)
- [x] Measure the CPU cost of opening NVML for every state request (5 ms each, not worth changing)
- [x] Check the HN7306WV kernel patch against 7.4-rc3 and correct its build steps
- [x] asusctl fork: stop a second ROG Control Center from taking over the first one's bus name
- [x] asusctl fork: read the dGPU at most once a minute on battery
- [x] asusctl fork: keep a refused tuning request's message visible
- [x] asusctl fork: merge upstream `main`, build and install ROG Control Center
- [ ] Update the `asusctl` package once a release has upstream cc3e8f33 and ecf82a1f (low priority: a running `nvidia-powerd` does not keep the dGPU awake)
- [ ] Decide whether Gaming should allow 100 W: the working filter now holds it at its configured 95 W
- [x] Remove the pre-rename autostart entry `~/.config/autostart/rog-control-center.desktop`
- [ ] Find out what refused 4 of 8 suspends (`/sys/power/suspend_stats/fail`, errno -1, no device named); needs `journalctl -k -g 'PM:|NVRM: PM'` right after the next one
