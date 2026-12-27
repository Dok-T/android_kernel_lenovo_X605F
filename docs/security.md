# Security

## Sources

- Base: Linux 4.19.325, the last 4.19 of kernel.org, with the Qualcomm code for the MSM8953.
- r44 adds 162 commits, for 160 CVE. 157 come from the [Civil Infrastructure Platform](https://git.kernel.org/pub/scm/linux/kernel/git/cip/linux-cip.git), which still maintains 4.19, version `v4.19.325-cip137`. The link between a CVE and its fix comes from [vulns.git](https://git.kernel.org/pub/scm/linux/security/vulns.git).
- Only the files that this kernel compiles were looked at. Up to cip136, 609 fixes were read and one was missing (CVE-2026-64188, `rmnet`). CVE-2025-39760 (USB) comes from the mainline kernel.
- 151 commits are the same as the published ones, compared line by line. 11 were adapted, each with a note `[ x605f: … ]` in its message.

## Not covered

- The code that only Qualcomm, Lenovo or Prima (Wi-Fi) has: CIP does not contain it.
- 74 other fixes of cip137, without a CVE.
- The drivers that r48 turns on: the review was made with the configuration of r43, which did not compile them.
- The 3.18 kernel of the branch `official-3.18.120`.

## Choices

- `SECURITY_PERF_EVENTS_RESTRICT`: an application cannot use the performance counters, as with Lenovo.
- The ION cache commands check the origin of the buffer (`5edc1cd4f7`).
- KernelSU gives root. Without its manager and an authorised application, `su` gives nothing.
- The overclock and fast charge variants change no security option.

## Fixes of r44

CVE | fix | commit | state
---:|:----|:-------|:-----
CVE-2026-80814 | rndis_host: add overflow check in rndis_rx_fixup() | `677e2b7b89` | as published
CVE-2026-80808 | ext4: stop retrying saturated xattr cache entries | `1d20641141` | as published
CVE-2026-74582 | packet: use consistent hard_header_len in non-ring send paths | `f5ba8729e1` | as published
CVE-2026-74668 | packet: use consistent hard_header_len in TX_RING send path | `176c11d5d9` | as published
CVE-2026-80793 | ipv4: reject undersized MTUs in ip_do_fragment() | `191510f86b` | as published
CVE-2026-99998 | HID: magicmouse: Prevent out-of-bounds (OOB) read during DOUBLE_REPORT_ID | `151fab8341` | as published
CVE-2026-80781 | HID: core: fix OOB read of field->usage in hid_set_field() | `638a35ae54` | as published
CVE-2026-64581 | xfrm: fix sk_dst_cache double-free in xfrm_user_policy() | `ea2edde3eb` | as published
CVE-2026-80918 | HID: core: fix number/pointer type confusion on long items | `fe5bcbeca0` | as published
CVE-2026-80590 | inet: frags: strip GSO state from fragments before reassembly | `45ddd3cadd` | as published
CVE-2024-46754 | bpf: Remove tst_run from lwt_seg6local_prog_ops. | `0d9340eeb7` | as published
CVE-2024-58094 | jfs: add check read-only before truncation in jfs_truncate_nolock() | `4092e1d603` | as published
CVE-2024-58095 | jfs: add check read-only before txBeginAnon() call | `99f34666bc` | as published
CVE-2026-53089 | bpf: Fix use-after-free in offloaded map/prog info fill | `67933778aa` | as published
CVE-2026-72323 | ipv4: igmp: Fix potential UAF in igmp_gq_start_timer() | `df9d958292` | as published
CVE-2026-80807 | nilfs2: reject invalid block index in GC ioctl | `e67a049101` | as published
CVE-2026-80782 | HID: magicmouse: do not keep a stale msc->input if no input is claimed | `d17d7a4c12` | as published
CVE-2026-80844 | xfrm: ah6: validate routing header segments_left | `d8ecd67233` | as published
CVE-2026-80843 | xfrm: fix xfrm_state_construct() auth-trunc leak | `f00b2c6b13` | as published
CVE-2026-80830 | usb: core: Add lock to usb_wakeup_notification() | `f280c3911b` | as published
CVE-2026-80829 | ALSA: usb-audio: fix OOB write in snd_usbmidi_novation_output() | `0dc1d1ede9` | as published
CVE-2026-80824 | usb: usbfs: fix use-after-free of usb_device in usbdev_release() | `ffb55b1059` | as published
CVE-2026-89753 | mm/vmscan: report RCU-tasks quiescent states in shrink_lruvec() | `dbe531f2cd` | as published
CVE-2026-89749 | tracing: Fix crash passing ERR_PTR to kthread_stop() | `d18b4fb3ae` | as published
CVE-2026-89741 | Revert "media: v4l2-dev: fix error handling in __video_register_device()" | `c135a26092` | as published
CVE-2026-89732 | usb: gadget: f_fs: Prevent deadlock during ep0 read loop | `ce31a9cdee` | as published
CVE-2026-89726 | lib/ucs2_string.c: fix out-of-bounds read in ucs2_strnlen() | `71a0f04c1a` | as published
CVE-2026-89723 | nilfs2: fix slab-out-of-bounds in nilfs_direct_propagate after truncation | `39c9206088` | as published
CVE-2026-93213 | of: fix out-of-bounds read in of_alias_scan() stem parser | `6053c79839` | as published
CVE-2026-89643 | audit: avoid dropping live tree ref on fsnotify rule autoremove | `d75be61901` | as published
CVE-2026-89563 | ip6_tunnel: use skb_cow_head() in ip6_tnl_xmit() | `a4735c751f` | as published
CVE-2026-89551 | SUNRPC: xdr_buf_trim: clamp buf->len to avoid underflow | `0e816b86a5` | as published
CVE-2026-89548 | SUNRPC: always drain cache_cleaner before destroying a cache_detail | `22bf173901` | as published
CVE-2026-89540 | sunrpc: init gssp_lock before publishing proc entry | `142e053d8c` | as published
CVE-2026-89538 | SUNRPC: Reject krb5 v2 wrap tokens with oversized ec field | `00a6064021` | as published
CVE-2026-89525 | udf: reject VAT indexes equal to the entry count | `5b9dd483fe` | as published
CVE-2026-89479 | sctp: stop processing a packet once its association is deleted | `26cc885cc3` | as published
CVE-2026-89478 | sctp: drop a chunk if its transport was removed | `7f5ead889c` | as published
CVE-2026-89477 | sctp: fix NULL deref on untransmitted RECONF completion | `358468db0b` | as published
CVE-2026-81000 | net: tun: bound receive headroom | `f20eb02b1b` | as published
CVE-2026-80963 | dm-stats: fix a crash if allocation of per-cpu data fails | `95a5be8754` | as published
CVE-2026-89736 | usb: gadget: u_audio: Fix use-after-free on sound card disconnect | `b496d60b4e` | as published
CVE-2026-80977 | net: skbuff: don't touch shared zerocopy state in skb_tx_error() | `d241780f2d` | as published
CVE-2026-90049 | net: skbuff: don't skb_tx_error() the source skb in skb_zerocopy() | `d7156b480a` | as published
CVE-2026-90033 | ALSA: usb-audio: fix OOB write in snd_usbmidi_us122l_output() | `30b568d49a` | as published
CVE-2026-89997 | dm: fix resume-vs-remove race | `955085675e` | as published
CVE-2026-89982 | i2c: mux: Fix channel node leak on adapter add failure | `6b185af6d9` | as published
CVE-2026-43088 | net: af_key: zero aligned sockaddr tail in PF_KEY exports | `79c032ccc5` | as published
CVE-2026-93189 | HID: core: quiesce input in hid_hw_stop() to prevent use-after-free | `aa5cf5082f` | as published
CVE-2026-93120 | usb: gadget: configfs: fix out-of-bounds read of qw_sign | `121f64f651` | as published
CVE-2026-93055 | UDF symlink pathComponent header OOB read | `2d9b0e1398` | as published
CVE-2026-93054 | uio: Fix stale info pointer in failed registration path | `0f75fcb742` | as published
CVE-2026-92524 | irqchip/gic-v3-its: Prevent leak in its_vpe_irq_domain_alloc() | `3bfdc84dc0` | as published
CVE-2026-93268 | ext4: skip extra isize expansion during mount to prevent deadlock | `d767a6f1e1` | as published
CVE-2026-90434 | isofs: release zisofs block pointer buffer head | `1b18adf972` | as published
CVE-2026-90420 | nilfs2: fix infinite loop in nilfs_clean_segments() | `a996a05356` | as published
CVE-2026-90419 | nilfs2: prevent out-of-bounds read in super root block parsing | `e7c25e4c05` | as published
CVE-2026-90360 | regulator: core: use system_freezable_wq for init complete work | `aeb2d74c25` | as published
CVE-2026-90318 | fat: release buffer head after rebuilding parent | `7fb1091120` | as published
CVE-2026-89784 | SUNRPC: check rpc_sockaddr2uaddr() return value in rpcb_register_inet4/6 | `4faa684fdb` | as published
CVE-2026-90203 | Squashfs: check block offset is not negative | `ad44ffe92d` | as published
CVE-2026-90151 | NFSv4: remove callback IDR entry on client allocation failure | `d37ad37d0d` | as published
CVE-2026-90114 | net: bridge: Reject descending VLAN tunnel ranges | `32a0ed1c87` | as published
CVE-2026-90103 | NFSv4.2: fix LAYOUTSTATS send buffer exhaustion | `fa98151c45` | as published
CVE-2026-90075 | net/sched: fq_codel: clamp default quantum and mtu | `191a3f26e6` | as published
CVE-2026-90068 | ASoC: dapm: Fix off-by-one check on the second enum channel | `c5bbd41456` | as published
CVE-2026-90058 | net/sched: bound qdisc_pkt_len to prevent qdisc soft lockup | `acbf32a2a9` | as published
CVE-2026-90054 | tcp: fix corruption of urgent data on multi-segment retransmit | `d4a2dcbdb0` | as published
CVE-2026-97487 | jfs: handle set_blocksize failures | `a46e7f0a4d` | as published
CVE-2026-98879 | isofs: handle set_blocksize failures | `5bb76fcb19` | as published
CVE-2026-97483 | usb: core: hcd: fix possible deadlock in rh control transfers | `ba46f27b83` | as published
CVE-2026-98877 | irqchip/gic-v4: Don't advertise VLPIs if no ITS is probed | `94120b4122` | as published
CVE-2026-97472 | ipv6: addrconf: fix temp address generation after prefix deprecation | `8df560299b` | as published
CVE-2026-97443 | perf/ftrace: Fix WARNING in __unregister_ftrace_function | `abe556f424` | as published
CVE-2026-97430 | xhci: Prevent queuing new commands if xhci is inaccessible | `058b4727ed` | as published
CVE-2026-97417 | netfilter: nf_conntrack: use get_unaligned_be32() in tcp_sack() | `edf5778b6b` | as published
CVE-2026-97416 | btrfs: balance: fix potential bg lookup failure in btrfs_may_alloc_data_chunk() | `14f9ca9f4b` | as published
CVE-2026-97408 | Bluetooth: L2CAP: validate connectionless PSM length | `221a771534` | as published
CVE-2026-98873 | netfilter: nf_conntrack_expect: zero at allocation time | `de5d814fbc` | as published
CVE-2026-98158 | ppp_async: drop the errored frame instead of resetting its headroom | `75ce43d322` | as published
CVE-2026-98157 | EDAC/device_sysfs: Use kstrtouint() for poll_msec to prevent truncation | `e90ca3a2ec` | as published
CVE-2026-98130 | sctp: fix a TOCTOU race in SCTP_CMD_TIMER_START | `f3b0d3ec08` | as published
CVE-2026-98123 | sctp: fix soft lockup from unpadded ASCONF-ACK parameter iteration | `37619d80e0` | as published
CVE-2026-98096 | ipv6: sr: restore network header before routing and forwarding | `1a41756aa9` | as published
CVE-2026-98095 | af_packet: Don't cast tpacket_hdr.tp_len to int in tpacket_parse_header(). | `32e348dca3` | as published
CVE-2026-98080 | btrfs: do not force reloc root creation during qgroup_account_snapshot() | `f319e19e02` | as published
CVE-2026-98022 | net: cap tx_queue_len at S16_MAX to prevent oversized ring allocations | `e84c4f5823` | as published
CVE-2026-97998 | netfilter: nfnetlink_log: cope with concurrent instance destruction | `e5fc016a4a` | as published
CVE-2025-21759 | ipv6: mcast: extend RCU protection in igmp6_send() | `2cd28631f2` | as published
CVE-2026-98345 | wifi: cfg80211: check IP header size in cfg80211_classify8021d() | `edd8089e07` | as published
CVE-2026-98340 | wifi: cfg80211: only group hidden BSSes with beacon entries | `f7fb412812` | as published
CVE-2026-98314 | ALSA: pcm: set timer->private_data before registering the PCM timer | `29f690e7ae` | as published
CVE-2026-98300 | tcp: Don't call skb_clone_and_charge_r() for close()d listener in tcp_v6_do_rcv(). | `4a7026aeac` | as published
CVE-2026-98255 | tcp: exclude old ACKs from tcp fast path | `e67ede6410` | as published
CVE-2026-98241 | ipv6: xfrm: use full sockets in local error paths | `bdbbb6f36e` | as published
CVE-2026-98233 | net/packet: clear RX owner on VNET header error | `90aa339b28` | as published
CVE-2026-98205 | Input: evdev - zero absinfo before partial copy in EVIOCSABS | `9e29922ddf` | as published
CVE-2026-98201 | Input: zero ff_effect before compat copy in input_ff_effect_from_user | `8842641d45` | as published
CVE-2026-99313 | HID: logitech-hidpp: fix race condition when accessing stale stack pointer | `479a16c8e4` | as published
CVE-2026-98383 | bpf: Disallow bpf_skb_pull_data() for LWT_SEG6LOCAL | `602cd2fd8f` | as published
CVE-2026-98636 | squashfs: Add dictionary size range check to prevent shift-out-of-bounds | `83e7c87757` | as published
CVE-2026-98624 | netfilter: nfnetlink_queue: hold nfnl mutex in event notifier | `f43237ea82` | as published
CVE-2026-98614 | sctp: avoid livelock while updating retransmit path | `9fe158fe69` | as published
CVE-2026-98597 | net: usb: sr9700: include receive overhead in the length check | `834183b340` | as published
CVE-2026-98573 | net: skbuff: fix pull-bound underflow in skb_checksum_setup_ipv6() | `482c040d72` | as published
CVE-2026-98567 | net: xps: reject an out of range traffic class | `1e2b4e2156` | as published
CVE-2026-98554 | vlan: ensure sufficient headroom in vlan_dev_hard_header() | `c5ea97718c` | as published
CVE-2026-98548 | sctp: discard the rest of the packet on a stale-cookie error | `0079f375e2` | as published
CVE-2026-98537 | workqueue: Fix NULL current_pwq deref in flush dependency check | `d34fe8c13f` | as published
CVE-2026-98499 | HID: wacom: fix OOB read in wacom_wac_pen_serial_enforce() | `617d25badf` | as published
CVE-2026-98379 | netfilter: ip6t_rpfilter: reject routes without inet6_dev | `34a202a4a2` | as published
CVE-2026-98461 | Bluetooth: hci_sock: validate event length before filtering | `65e0934572` | as published
CVE-2026-98460 | Bluetooth: hci_sock: reject out-of-range OCF values | `2b9c783168` | as published
CVE-2026-98457 | Bluetooth: L2CAP: validate frame length before control and FCS access | `ea51195393` | as published
CVE-2026-74663 | net/sched: reject overly deep qdisc hierarchies | `0a83be9fe1` | as published
CVE-2026-74666 | packet: synchronize pressure clearing with ring reconfiguration | `821c1ec60d` | as published
CVE-2026-74662 | inet: frags: publish queues before arming timer | `173ce08949` | as published
CVE-2026-80536 | xfs: bounds-check buffer log item's dirty bitmap | `e8b2718e67` | as published
CVE-2026-53275 | ipv6: mcast: Fix use-after-free when processing MLD queries | `195b6ce0ee` | as published
CVE-2026-89549 | sunrpc: route to a populated pool in svc_pool_for_cpu() | `dbd5a6c02a` | as published
CVE-2026-89542 | SUNRPC: harden gss_krb5_unwrap_v2 against short tokens | `ba990f4f2c` | as published
CVE-2026-89541 | SUNRPC: harden gss_unwrap_resp_priv length checks | `31127b0019` | as published
CVE-2026-72255 | netfilter: nf_queue: pin bridge device while NFQUEUE holds fake dst | `31a17de6fc` | as published
CVE-2026-89595 | fsnotify: Fix stale object mask after concurrent mark updates | `32f0a452c7` | as published
CVE-2026-43198 | tcp: fix potential race in tcp_v6_syn_recv_sock() | `dcb2d1b726` | as published
CVE-2026-89515 | scsi: core: Fill in DMA padding bytes in scsi_alloc_sgtables() | `11e88fe169` | as published
CVE-2026-89999 | HID: wacom: validate report length in wacom_intuos_pro2_bt_irq | `01efd6c17c` | as published
CVE-2026-90015 | xhci: fix lost bounce buffers on TDs spanning several ring segments | `7a2282a862` | as published
CVE-2026-74268 | tcp: clear sock_ops cb flags before force-closing a child socket | `c013fab205` | as published
CVE-2026-89783 | xfrm6: fix out-of-bounds write in xfrm6_input_addr() when secpath is full | `066b159de7` | as published
CVE-2026-90284 | firmware_loader: do not queue completed sysfs fallback requests | `e2430ac427` | as published
CVE-2026-90102 | NFSv4/pnfs: key the data server cache on the NFS version | `4ac73955a8` | as published
CVE-2026-97958 | net/sched: cls_api: Don't replay RTM_GETCHAIN in tc_ctl_chain(). | `ec616c146c` | as published
CVE-2026-97905 | cpufreq: zero-initialize policy cpumask before sysfs publication | `c762de3b58` | as published
CVE-2026-97904 | cpufreq: initialize policy rwsem before sysfs publication | `d21b611a66` | as published
CVE-2026-97598 | ipv4: fib: bound automatic table ID allocation | `125ce6a11b` | as published
CVE-2026-93287 | i2c: smbus: reject oversized block transfers in the common path | `1f4d62723a` | as published
CVE-2022-50406 | iomap: iomap: fix memory corruption when recording errors during writeback | `f821ec1ca1` | as published
CVE-2026-98531 | ipv6: sr: enforce exact attribute length for SEG6_ATTR_DST | `57206a0bcf` | as published
CVE-2026-98380 | net/sched: reject IDR error pointers when deleting actions | `e3cfebebd8` | as published
CVE-2026-98491 | net: openvswitch: conntrack: avoid modifying shared unconfirmed ct entry | `4d665e7012` | as published
CVE-2026-98276 | net: lock the socket in sock_gettstamp() | `8a740b19b9` | as published
CVE-2026-98532 | ipv6: do not let ipv6_find_hdr() return an offset past the packet end | `d700a307b4` | as published
CVE-2026-99999 | ipv4: validate checksum_start before completing checksum | `692c14920d` | as published
CVE-2026-90334 | tty: clear cdev pointer after cdev_add() failure | `786e14c6a7` | as published
CVE-2026-98432 | ipv4: free inet_opt and ireq_opt after an RCU grace period | `a01d647401` | as published
CVE-2026-89979 | ALSA: pcm: Fix race between non-atomic ops and trigger-start | `23003fd2b5` | adapted
CVE-2026-89780 | net: qualcomm: rmnet: restore skb->dev on deaggregated frames | `182b4847da` | adapted
CVE-2026-93816 | f2fs: validate inline dentry name lengths before conversion | `bb32f79e2f` | adapted
CVE-2026-97940 | ipv6: fix fib6 walker UAF on seq stop | `e59368760f` | adapted
CVE-2026-80978 | net: cap advertised IP tunnel headroom | `a598f19c9e` | adapted
CVE-2026-80912 | selinux: reject an unclaimed class value in security_get_classes() | `6ad3022b28` | adapted
CVE-2025-40123 | bpf: Enforce expected_attach_type for tailcall compatibility | `7556047a31` | adapted
CVE-2026-98299 | tcp: do not let tcp_rmem be set below 4096 | `ea89464c03` | adapted
CVE-2026-98643 | bpf: Fix out-of-bounds read of rtt_min in sock_ops | `d82592bb3f` | adapted
CVE-2026-89476 | sctp: fix stream->outcnt underflow on duplicate RECONF responses | `f1a7dfbfb6` | as published
CVE-2026-64188 | net: qualcomm: rmnet: fix endpoint use-after-free in rmnet_dellink() | `689151c151` | adapted
CVE-2025-39760 | usb: core: config: Prevent OOB read in SS endpoint companion parsing | `39c721ac55` | adapted
CVE-2019-20812, CVE-2026-98547 | af_packet: fix integer overflow in prb_calc_retire_blk_tmo() | `2577a2708d` | as published
