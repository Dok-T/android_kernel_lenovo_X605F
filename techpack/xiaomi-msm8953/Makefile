ifeq ($(CONFIG_MACH_XIAOMI_MSM8953),y)
obj-$(CONFIG_MACH_XIAOMI_MSM8953) += mach/
obj-$(CONFIG_INPUT_TOUCHSCREEN) += touchscreen/
obj-y += pmic/
obj-y += power_supply/
obj-y += vibrator/
obj-y += fingerprint/
obj-y += ir/
obj-y += leds/

else ifeq ($(CONFIG_MACH_LENOVO_X605F),y)
# Lenovo TB-X605F: the PMIC, Type-C and haptics drivers only
obj-y += pmic/
obj-y += power_supply/
obj-y += vibrator/

else
ccflags-y := -Wno-unused-function
obj-y := stub.o
endif
