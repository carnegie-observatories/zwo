# gcamzwo settings

One `.ini` per guider (`gcamzwo -f <file>`), by site: `baade_gcam`,
`clay_gcam`, `swope_gcam`, `sbs_gcam` (the SBS lab).

lco-ansible (`roles/gcam`) installs these files on the guider computers:
each guider in a host's `gcam_guiders` names its file here, e.g.
`ini: swope_gcam/swope-g1.ini`, and the role copies it, as it is at the
commit pinned in `gcam_ini_ref`, to `/usr/local/etc/gcam/<guider>.ini`.

| File | Computer | Guider |
|---|---|---|
| `swope_gcam/swope-g1.ini` | swope-obs | Swope guider 1, OCIW camera (gcamserver) |
| `swope_gcam/swope-g2.ini` | swope-obs | Swope guider 2, ASI294MM-P |
| `clay_gcam/mike.ini` | instmike | MIKE slit viewer |
| `sbs_gcam/pfs-sv.ini`, `mike-sv.ini` | sbs-inst1 | slit viewers on local emulators |
| `sbs_gcam/probe1.ini`, `probe2.ini` | zwo-ui | SBS guider bench probe cameras |

To change a deployed guider, change its file here, then move
`gcam_ini_ref` in lco-ansible to the new commit and re-run the playbook.
Settings an observer saves from gcamzwo stay on that computer until the
next run, which puts this file back: copy them here to keep them.
