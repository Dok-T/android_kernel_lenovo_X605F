#!/usr/bin/env bash
# IDs that LK compares, and the differences between the two models: check-dtbs.sh <TB-X605F DTB> <TB-X605L DTB>
# In the Lenovo boot image, the trees of the TB-X605F and of the TB-X605L only differ in the model, the compatible, the
# msm-id and the IPA of the mobile data, off on the Wi-Fi model.
set -euo pipefail
f=$1 l=$2
ids() { fdtget -t u "$1" / qcom,msm-id; fdtget -t u "$1" / qcom,board-id; fdtget -t x "$1" / qcom,pmic-id; }
test "$(ids "$f")" = $'351 0\n8 0\n10016 10011 0 0'
test "$(ids "$l")" = $'338 0\n8 0\n10016 10011 0 0'
for n in /soc/qcom,ipa@07900000 /soc/qcom,rmnet-ipa; do
  test "$(fdtget -t s "$f" "$n" status)" = disabled
  test "$(fdtget -t s "$l" "$n" status)" = ok
done
test "$(fdtget -t s "$f" / model)" = "Qualcomm Technologies, Inc. SDA450 + PMI8950 MTP"
test "$(fdtget -t s "$l" / model)" = "Qualcomm Technologies, Inc. SDM450 + PMI8950 MTP"
# model, compatible, msm-id, msm-name and the two status lines: nothing else
changed=$(diff <(dtc -q -I dtb -O dts "$f") <(dtc -q -I dtb -O dts "$l") | grep -c '^>' || true)
test "$changed" -eq 6
echo "Verified $(basename "$f") and $(basename "$l"): LK IDs, IPA, $changed lines apart"
