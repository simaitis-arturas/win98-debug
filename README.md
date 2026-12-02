# win98-debug: finding out what is wrong on a Windows 98 machine

Unofficial: not made or supported by Microsoft or Sony.

## DevScan: a Device Manager scanner

`DEVSCAN.EXE` lists every device Windows 98 knows about and sorts it by what
it needs, worst first. It also writes `DEVSCAN.TXT` next to itself after
every scan, so the report can be brought back from the computer.

| Status | Meaning |
|---|---|
| No driver | "Other devices": Windows has no driver (usually Code 28) |
| Problem | yellow "!" in Device Manager: Code N, with Device Manager's explanation |
| Missing file | a driver is configured, but a file it names is not on disk |
| Disabled | turned off in Device Manager or in the BIOS |
| Basic driver | works with a stand-in driver (Standard VGA, Default Monitor) |
| Not needed? | works, but this computer probably doesn't need it: Dial-Up Adapter, VPN adapter, a modem, serial/printer ports found by legacy detection |
| OK | working |
| Not present | remembered by Windows, but not there now. Hardware of another computer (such as a virtual machine's 440BX/PIIX4 chipset) is marked as a leftover. |

The report also lists **unused driver entries**: driver settings under
`Services\Class` that no device points to any more.

For the Sony VAIO VPCW11S1E, DevScan knows each chip by its PCI/USB id and
says what to do about it (nearly always: run WIN98PC's `SETUP.EXE`). DevScan only
reports; it changes nothing.

### How it reads the data

The same places Device Manager reads:

- `HKEY_DYN_DATA\Config Manager\Enum\*`: live devices (`HardwareKey`, `Problem`, `Status`)
- `HKLM\Enum\<bus>\<id>\<instance>`: every device Windows remembers
- `HKLM\System\CurrentControlSet\Services\Class`: classes (`NoDisplayClass`) and driver settings
- driver files: `NTMPDriver` in `SYSTEM32\DRIVERS`, `PortDriver` in `SYSTEM\IOSUBSYS`,
  `DeviceVxDs` in `SYSTEM` or `SYSTEM\VMM32`. Microsoft VxDs that have no file of
  their own are built into `VMM32.VXD` and are not reported as missing.

`DEVSCAN.EXE /report` scans, writes `DEVSCAN.TXT` and exits without a window.

### Build

```sh
./build.sh        # host tests, then build/DEVSCAN.EXE
```

Needs `i686-w64-mingw32-gcc` (`brew install mingw-w64`), clang and python3.

## win98-pc

The Setup in [win98-pc](https://github.com/simaitis-arturas/win98-pc) finds the devices its
drivers are for with its own copy of this scan (`src/scan.c`, `devinfo.c`,
`report.c`). The two copies are separate: a fix in one is not in the other
unless it is made there too.

No vendor file is in this repository, and none may be added.

## Licence

MIT: see `LICENSE`.
