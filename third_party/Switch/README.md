# Nintendo Switch wired USB output

[CrossPad’s wired profile](../../src/switch_wired.cpp) uses the gamepad descriptors, strings and button layout from [GP2040-CE SwitchDescriptors.h](https://github.com/OpenStickCommunity/GP2040-CE/blob/019b64a459eafa77dad8251e2b15ffa79631292c/headers/drivers/switch/SwitchDescriptors.h). See the [MIT license](LICENSE).

[The report encoder](../../src/switch_wired_report.h) maps CrossPad inputs to that eight-byte report. Switch Dual adds a second copy of the gamepad interface with its own interrupt endpoints. Each interface carries one player's input.
