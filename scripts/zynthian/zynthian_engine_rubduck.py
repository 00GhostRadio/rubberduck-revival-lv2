# -*- coding: utf-8 -*-
# RubDuck Standalone on VNC :1. Encoder pages match the JUCE panels and send
# MIDI CC into that same process (see PluginProcessor::handleMidi).
import logging
import os
from time import sleep

import zynautoconnect
from zyngine.zynthian_engine import zynthian_engine

RUBDUCK_BIN = os.environ.get("RDBIN", "/opt/rubduck/RubDuck")


def knob(symbol, name, cc, group, priority, default=64):
    return [symbol, {
        "name": name,
        "midi_cc": cc,
        "value": default,
        "value_min": 0,
        "value_max": 127,
        "group_name": group,
        "group_symbol": group.lower(),
        "display_priority": priority,
    }]


def choice(symbol, name, cc, group, priority, labels, default=0):
    return [symbol, {
        "name": name,
        "midi_cc": cc,
        "value": default,
        "value_min": 0,
        "value_max": len(labels) - 1,
        "labels": labels,
        "ticks": list(range(len(labels))),
        "group_name": group,
        "group_symbol": group.lower(),
        "display_priority": priority,
    }]


def toggle(symbol, name, cc, group, priority, default=0):
    return [symbol, {
        "name": name,
        "midi_cc": cc,
        "value": default,
        "value_min": 0,
        "value_max": 1,
        "is_toggle": True,
        "group_name": group,
        "group_symbol": group.lower(),
        "display_priority": priority,
    }]


class zynthian_engine_rubduck(zynthian_engine):
    _ctrls = [
        knob("cutoff", "Cut Off", 74, "Filter", 800, 64),
        knob("resonance", "Resonance", 71, "Filter", 800, 32),
        knob("modulation", "Modulation", 1, "Filter", 800, 64),
        knob("squelch", "Squelch", 77, "Filter", 800, 32),
        knob("attack", "Attack", 73, "Envelope", 700, 127),
        knob("decay", "Decay", 75, "Envelope", 700, 64),
        knob("accent", "Accent", 16, "Envelope", 700, 102),
        knob("drive", "Drive", 78, "Envelope", 700, 32),
        choice("osc1", "Osc 1", 22, "Oscillators", 600, ["Triangle", "Saw/Pulse", "Saw", "Square"], 1),
        choice("osc2", "Osc 2", 23, "Oscillators", 600, ["Sine", "Saw", "Noise"], 1),
        knob("mix", "Mix", 25, "Oscillators", 600, 0),
        knob("tune", "Tune", 26, "Oscillators", 600, 64),
        toggle("osc2x2", "Osc2 x2", 24, "Osc 2", 590, 1),
        toggle("tweak", "Tweak", 79, "Osc 2", 590, 0),
        toggle("tweet", "Tweet", 80, "Osc 2", 590, 1),
        toggle("modification", "Filter Mod", 81, "Osc 2", 590, 1),
        knob("delaytime", "Delay Time", 27, "Effects", 500, 0),
        knob("delaygain", "Delay Gain", 28, "Effects", 500, 64),
        knob("feedback", "Feedback", 29, "Effects", 500, 64),
        knob("distgain", "Dist Gain", 30, "Effects", 500, 0),
        knob("volume", "Volume", 7, "Master", 400, 64),
        knob("distdrive", "Dist Drive", 31, "Master", 400, 64),
        choice("engine", "Engine", 36, "Master", 400, ["V1 (1.02)", "V2 (2.12)"], 0),
        choice("source", "Source", 34, "Master", 400, ["Patterns", "MIDI notes"], 0),
        choice("pattern", "Pattern", 32, "Sequencer", 300,
               ["0", "1", "2", "3", "4", "5", "6", "7", "8", "9", "A", "B", "C", "D", "E", "F"], 0),
        choice("playmode", "Play Mode", 33, "Sequencer", 300, ["Single", "Sequence", "Shuffle"], 0),
        choice("quantize", "Change", 35, "Sequencer", 300, ["Next bar", "Next step", "Immediate"], 0),
        toggle("play", "Play", 118, "Sequencer", 300, 0),
        choice("rangestart", "Range From", 37, "Range", 200,
               ["0", "1", "2", "3", "4", "5", "6", "7", "8", "9", "A", "B", "C", "D", "E", "F"], 0),
        choice("rangeend", "Range To", 38, "Range", 200,
               ["0", "1", "2", "3", "4", "5", "6", "7", "8", "9", "A", "B", "C", "D", "E", "F"], 0),
        toggle("length32", "32 steps", 39, "Range", 200, 0),
    ]

    def __init__(self, state_manager=None):
        super().__init__(state_manager)
        self.name = "RubDuck"
        self.nickname = "RD"
        self.type = "MIDI Synth"
        self.options["midi_chan"] = True
        self.options["replace"] = True
        self.jackname = "RubDuck"
        self.command = RUBDUCK_BIN
        self.command_prompt = None
        self.command_env = os.environ.copy()
        self.config_remote_display()
        if "DISPLAY" not in self.command_env:
            self.command_env["DISPLAY"] = ":1"

    def start(self):
        if not os.path.isfile(RUBDUCK_BIN):
            logging.error(f"RubDuck binary missing: {RUBDUCK_BIN}")
            return False
        # One window: reuse the app if it is already on the VNC.
        if os.path.exists("/proc") and os.system("pgrep -x RubDuck >/dev/null") == 0:
            logging.info("RubDuck already running")
            return True
        ok = super().start()
        for _ in range(40):
            sleep(0.25)
            try:
                if zynautoconnect.get_ports(self.jackname):
                    break
            except Exception:
                pass
        try:
            zynautoconnect.autoconnect()
        except Exception as err:
            logging.warning(f"RubDuck autoconnect: {err}")
        return ok

    def stop(self):
        # Leave the VNC window up; the chain only disconnects MIDI/audio.
        pass

    def send_controller_value(self, zctrl):
        if zctrl.midi_cc is None:
            return
        chan = 0
        try:
            chan = zctrl.processor.midi_chan
            if chan is None or chan < 0:
                chan = 0
        except Exception:
            chan = 0
        val = int(zctrl.value)
        if zctrl.is_toggle:
            val = 127 if val else 0
        self.state_manager.zynmidi.set_midi_control(chan, int(zctrl.midi_cc), max(0, min(127, val)))

    def get_bank_list(self, processor=None):
        return [("", None, "Default", None)]

    def get_preset_list(self, bank, processor=None):
        return [("", None, "Init", None)]

    def set_preset(self, processor, preset, preload=False):
        return True
