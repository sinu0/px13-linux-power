# Upstream kernel support

The `px13_tgp_probe` module drives the same WMI device IDs as the kernel's
`asus-armoury` driver (`DGPU_SET_TGP`, `NV_DYN_BOOST`, `NV_THERM_TARGET`,
`PPT_PL1/2/3`). Its attributes return `ENODEV` on `HN7306WV` only because the
driver has no power limit entry for this board. The patch here adds one, with
the AC ranges from [`docs/FINDINGS.md`](../docs/FINDINGS.md). Once it is
merged, stock asusd and ROG Control Center can set these limits, and the
kernel module is no longer needed for them.

Battery (DC) limits are not included because they have not been measured;
without them the attributes return `ENODEV` on battery, as for other boards
that list AC data only.

## Testing on the running kernel

`asus-armoury` is a loadable module, so the patched driver can be built
outside the kernel tree and swapped in. On AC power:

```bash
# tag of the running kernel: v7.4-rc3 for 7.4.0-rc3-2-cachyos-rc, v7.3.5 for 7.3.5-2-cachyos
tag=v7.4-rc3
patch=$PWD/0001-platform-x86-asus-armoury-add-support-for-HN7306WV.patch
mkdir /tmp/armoury && cd /tmp/armoury
# firmware_attributes_class.h exists only up to 7.3; a 404 for it is fine on 7.4
for f in asus-armoury.c asus-armoury.h firmware_attributes_class.h; do
    curl -fsSL -o "$f" "https://git.kernel.org/pub/scm/linux/kernel/git/stable/linux.git/plain/drivers/platform/x86/$f?h=$tag"
done
patch asus-armoury.h "$patch"
echo 'obj-m += asus-armoury.o' > Kbuild
make -C /lib/modules/$(uname -r)/build M=$PWD LLVM=1 modules

sudo systemctl stop asusd       # asusd must not restore its values meanwhile
sudo rmmod asus_armoury && sudo insmod ./asus-armoury.ko
grep . /sys/class/firmware-attributes/asus-armoury/attributes/{nv_tgp,nv_dynamic_boost,nv_temp_target,ppt_pl1_spl}/{min,max}_value
sudo rmmod asus_armoury && sudo modprobe asus_armoury
sudo systemctl start asusd
```

The driver writes to the firmware only when an attribute is written, so
loading it and reading the ranges changes nothing.

The patch was written against 7.3. It also applies to 7.4-rc3 (with an offset)
and builds there; loading that build has not been tested.

## Sending

Review the patch, add your sign-off and send it to the x86 platform driver
maintainers and list, with the asus-linux maintainers in copy:

```bash
git am 0001-platform-x86-asus-armoury-add-support-for-HN7306WV.patch   # in a kernel tree
git commit --amend -s --no-edit
git send-email -1 \
    --to="Hans de Goede <hansg@kernel.org>" \
    --to="Ilpo Järvinen <ilpo.jarvinen@linux.intel.com>" \
    --cc="platform-driver-x86@vger.kernel.org" \
    --cc="Luke D. Jones <luke@ljones.dev>" \
    --cc="Denis Benato <denis.benato@linux.dev>"
```

The patch carries `Assisted-by: LLM` as required by
`Documentation/process/coding-assistants.rst`; only the submitter may add
`Signed-off-by`.
