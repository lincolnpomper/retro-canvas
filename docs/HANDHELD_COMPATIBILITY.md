# Handheld compatibility

Retro Canvas is in development. The current console target is the **Anbernic
RG DS Plus running ROCKNIX**. Its deployment, gameplay and live panel data have
been observed on the device; physical controls and the normal exit combination
still need verification. See [console deployment](DEPLOY_CONSOLE.md) for the
tested workflow and its limitations.

## What about other handhelds?

Stock OS integration has also been tested experimentally on the RG DS Plus.
Other combinations have not been validated and are not currently supported.
The following is an assessment of potential adaptation, not a compatibility
list or a promise of future support. Retro Canvas focuses on dual-screen
handhelds.

| Device and operating system | Outlook | Work likely needed |
| --- | --- | --- |
| RG DS Plus with Anbernic stock OS | Experimental; game launches and live data tested | Network command isolation and broader game and device validation remain. |
| RG DS Plus with another Linux distribution | Promising | Adapt installation, display management, RetroArch paths and controls to the distribution. |
| Original RG DS with ROCKNIX | Experimental; not yet tested on the device | A 640×480 launcher configuration is available; display names, controls and the RetroArch setup still need verification on the device. |
| Another dual-screen handheld with ROCKNIX | Potentially feasible | Adapt display detection, resolution, controls and device-specific integration. |
| Another dual-screen handheld with another Linux distribution | Potentially feasible, with more unknowns | Adapt both the device and operating-system integration. |
| Dual-screen Android handheld | Planned, not implemented | Android application and device-specific dual-screen integration are still needed. |

The original RG DS is a particularly interesting candidate because it is a
dual-screen device in the same family. Its screens are 640×480, compared with
1024×768 on the Plus ([RG DS specifications](https://anbernic.com/products/rgds),
[RG DS Plus specifications](https://anbernic.com/products/rg-ds-plus)). The
launcher supports a 640×480 configuration for the original device, but it has
not yet been verified on the hardware. It must not be treated as confirmed
support until device testing is complete.

## What affects compatibility?

The Canvas runtime uses C++ and SDL2, and obtains game data from RetroArch. The
console launcher and installer also depend on details of the current system:

- **Displays:** the launcher uses Sway/Wayland, specific display names and the
  selected model's resolution. Other display managers or screen arrangements need
  integration work. Layout readability and game scaling need device testing.
- **Hardware and libraries:** the packaged console executables target Linux
  ARM64. A different architecture or system environment may need another build
  or compatible dependencies.
- **Installation and controls:** deployment uses SSH and `/storage`; the normal
  game-launch integration depends on EmulationStation configuration. Paths,
  permissions, inputs and exit behavior can differ between systems.
- **RetroArch, core and game:** live data requires a compatible RetroArch build,
  core and supported ROM revision. A working emulator alone does not establish
  that memory reads work for every combination; these need to be tested.

The [RetroArch communication investigation](RETROARCH_COMMUNICATION_INVESTIGATION.md)
describes ongoing work and validation limits for the newer session handling,
including outstanding Linux/ROCKNIX work. Support should be assessed against the
specific project version and device being used.
