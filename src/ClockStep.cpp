#include "plugin.hpp"
#include <algorithm>
#include <cmath>

static float sanitizef(float x) {
	return std::isfinite(x) ? x : 0.f;
}
static float clampf(float x, float lo, float hi) {
	return x < lo ? lo : (x > hi ? hi : x);
}
static int clampi(int v, int lo, int hi) {
	return v < lo ? lo : (v > hi ? hi : v);
}

struct ClockStep : Module {
	enum ParamId {
		CH1_RATIO_PARAM, CH1_SWING_PARAM, CH1_RUN_PARAM,
		CH2_RATIO_PARAM, CH2_SWING_PARAM, CH2_RUN_PARAM,
		CH3_RATIO_PARAM, CH3_SWING_PARAM, CH3_RUN_PARAM,
		CH4_RATIO_PARAM, CH4_SWING_PARAM, CH4_RUN_PARAM,
		CH5_RATIO_PARAM, CH5_SWING_PARAM, CH5_RUN_PARAM,
		CH6_RATIO_PARAM, CH6_SWING_PARAM, CH6_RUN_PARAM,
		CH7_RATIO_PARAM, CH7_SWING_PARAM, CH7_RUN_PARAM,
		CH8_RATIO_PARAM, CH8_SWING_PARAM, CH8_RUN_PARAM,
		BPM_PARAM,
		RUN_PARAM,
		FREE_RUN_PARAM,
		PARAMS_LEN
	};
	enum InputId {
		MASTER_CLOCK_INPUT,
		CH2_CLOCK_INPUT,
		CH3_CLOCK_INPUT,
		CH4_CLOCK_INPUT,
		CH5_CLOCK_INPUT,
		CH6_CLOCK_INPUT,
		CH7_CLOCK_INPUT,
		CH8_CLOCK_INPUT,
		SWING_CV_INPUT,
		RESET_INPUT,
		RUN_INPUT,
		INPUTS_LEN
	};
	enum OutputId {
		CH1_CLOCK_OUTPUT,
		CH2_CLOCK_OUTPUT,
		CH3_CLOCK_OUTPUT,
		CH4_CLOCK_OUTPUT,
		CH5_CLOCK_OUTPUT,
		CH6_CLOCK_OUTPUT,
		CH7_CLOCK_OUTPUT,
		CH8_CLOCK_OUTPUT,
		RUN_OUTPUT,
		OUTPUTS_LEN
	};
	enum LightId { LIGHTS_LEN };

	static constexpr int CHANNELS = 8;
	static constexpr float PULSE_SECONDS = 0.005f;
	static constexpr float PULSE_VOLTS = 10.f;

	// Ratio indices 0-8: ÷8 ÷6 ÷4 ÷3 ÷2 ÷1 ×2 ×3 ×4
	static const char* ratioLabel(int idx) {
		static const char* labels[9] = {"÷8", "÷6", "÷4", "÷3", "÷2", "÷1", "×2", "×3", "×4"};
		return labels[clampi(idx, 0, 8)];
	}
	static float ratioFactor(int idx) {
		static const float factors[9] = {1.f / 8.f, 1.f / 6.f, 1.f / 4.f, 1.f / 3.f, 1.f / 2.f, 1.f, 2.f, 3.f, 4.f};
		return factors[clampi(idx, 0, 8)];
	}
	static bool isDivider(int idx) { return clampi(idx, 0, 8) <= 5; }
	static int divisorOf(int idx) {
		static const int divs[6] = {8, 6, 4, 3, 2, 1};
		return divs[clampi(idx, 0, 5)];
	}
	static int multiplierOf(int idx) { return clampi(idx, 6, 8) - 4; } // 6->2, 7->3, 8->4

	int ratioParamId(int c) const { return CH1_RATIO_PARAM + c * 3; }
	int swingParamId(int c) const { return CH1_SWING_PARAM + c * 3; }
	int runParamId(int c) const { return CH1_RUN_PARAM + c * 3; }
	int ownInputId(int c) const { return c == 0 ? MASTER_CLOCK_INPUT : CH2_CLOCK_INPUT + (c - 1); }

	// Per-channel ratio quantity: computed output BPM first, ratio in
	// parentheses, then `, no clock` / `, stopped` suffixes (locked format).
	struct RatioQuantity : ParamQuantity {
		int channel() const { return clampi(paramId / 3, 0, 7); }
		std::string getDisplayValueString() override {
			auto* m = dynamic_cast<ClockStep*>(module);
			int idx = clampi((int) std::round(sanitizef(getValue())), 0, 8);
			if (!m)
				return string::f("%d BPM (%s)", idx, ratioLabel(idx));
			int c = channel();
			float outBpm = m->effectiveBpmFor(c) * ratioFactor(idx);
			std::string s = (outBpm < 10.f)
				? string::f("%.1f BPM (%s)", (double) outBpm, ratioLabel(idx))
				: string::f("%d BPM (%s)", (int) std::lround(outBpm), ratioLabel(idx));
			if (m->isNoClock(c))
				s += ", no clock";
			if (m->isStoppedFor(c))
				s += ", stopped";
			return s;
		}
		void setDisplayValue(float displayValue) override {
			auto* m = dynamic_cast<ClockStep*>(module);
			if (!m)
				return;
			float eff = m->effectiveBpmFor(channel());
			if (!(eff > 0.f) || !std::isfinite(displayValue))
				return;
			float target = displayValue / eff;
			int best = 5;
			float bestDiff = 1e30f;
			for (int i = 0; i <= 8; i++) {
				float d = std::fabs(ratioFactor(i) - target);
				if (d < bestDiff) {
					bestDiff = d;
					best = i;
				}
			}
			setValue((float) best);
		}
	};

	// Swing quantity: knob percent normally; effective clamped percent
	// from the latest Swing CV snapshot while Swing CV is patched.
	// The effective value is display-string only so knob dragging still
	// maps the raw underlying position without a CV-offset jump.
	struct SwingQuantity : ParamQuantity {
		int channel() const { return clampi(paramId / 3, 0, 7); }
		float getDisplayValue() override {
			return clampf(sanitizef(getValue()), 0.f, 0.6f) * 100.f;
		}
		std::string getDisplayValueString() override {
			auto* m = dynamic_cast<ClockStep*>(module);
			if (m && m->swingCvIsConnected())
				return string::f("%d %%", (int) std::lround(clampf(m->effectiveSwingFor(channel()), 0.f, 0.6f) * 100.f));
			return ParamQuantity::getDisplayValueString();
		}
		void setDisplayValue(float displayValue) override {
			setValue(clampf(sanitizef(displayValue) / 100.f, 0.f, 0.6f));
		}
		std::string getUnit() override { return " %"; }
		int getDisplayPrecision() override { return 0; }
	};

	struct SourceState {
		bool hasEdge = false;
		bool valid = false;
		bool justMeasured = false;
		double lastEdgeTime = 0.0;
		double lastInterval = 0.0;
		double heldBpm = 120.0;
		bool validNow(double now) const {
			return valid && lastInterval > 0.0 && (now - lastEdgeTime) <= 2.0 * lastInterval;
		}
		void clear() {
			hasEdge = false;
			valid = false;
			justMeasured = false;
			lastEdgeTime = 0.0;
			lastInterval = 0.0;
			heldBpm = 120.0;
		}
	};

	struct ChannelState {
		long long counter = 0;
		double elapsed = 0.0;
		double predicted = 0.0;
		int nextSub = 1;
		int multCount = 1;
		bool parityDelayed = false;
		static constexpr int PENDING_MAX = 64;
		float pending[PENDING_MAX] = {};
		int pendingHead = 0;
		int pendingCount = 0;
		float pulseTimer = 0.f;
		int prevRatioIdx = -1;
		bool prevOwnPatched = false;
		bool prevRunOn = true;
	};

	ChannelState ch[CHANNELS];
	SourceState sources[CHANNELS]; // 0 = master, 1..7 = own inputs of channels 2..8
	dsp::SchmittTrigger masterTrigger;
	dsp::SchmittTrigger ownTriggers[CHANNELS];
	dsp::SchmittTrigger resetTrigger;
	double time = 0.0;
	double internalPhase = 0.0;
	bool runningNow = true;
	bool prevRunning = true;
	bool prevMasterPatched = false;
	float swingCvVolts = 0.f;
	bool swingCvConnected = false;

	ClockStep() {
		config(PARAMS_LEN, INPUTS_LEN, OUTPUTS_LEN, LIGHTS_LEN);

		static const int defaultRatio[CHANNELS] = {5, 4, 3, 2, 1, 0, 6, 7}; // ÷1 ÷2 ÷3 ÷4 ÷6 ÷8 ×2 ×3
		for (int c = 0; c < CHANNELS; c++) {
			int n = c + 1;
			configParam<RatioQuantity>(ratioParamId(c), 0.f, 8.f, (float) defaultRatio[c], string::f("Channel %d Ratio", n));
			paramQuantities[ratioParamId(c)]->snapEnabled = true;
			configParam<SwingQuantity>(swingParamId(c), 0.f, 0.6f, 0.f, string::f("Channel %d Swing", n));
			configSwitch(runParamId(c), 0.f, 1.f, 1.f, string::f("Channel %d Run", n), {"Off", "On"});
			paramQuantities[runParamId(c)]->randomizeEnabled = false;
		}
		configParam(BPM_PARAM, 30.f, 300.f, 120.f, "Master BPM", " BPM");
		paramQuantities[BPM_PARAM]->snapEnabled = true;
		configSwitch(RUN_PARAM, 0.f, 1.f, 1.f, "Master Run", {"Off", "On"});
		paramQuantities[RUN_PARAM]->randomizeEnabled = false;
		configSwitch(FREE_RUN_PARAM, 0.f, 1.f, 1.f, "Free Run", {"Off", "On"});
		paramQuantities[FREE_RUN_PARAM]->randomizeEnabled = false;

		configInput(MASTER_CLOCK_INPUT, "Master Clock Input");
		for (int c = 1; c < CHANNELS; c++)
			configInput(ownInputId(c), string::f("Channel %d Clock Input", c + 1));
		configInput(SWING_CV_INPUT, "Swing CV Input");
		configInput(RESET_INPUT, "Reset Input");
		configInput(RUN_INPUT, "Run Input");

		for (int c = 0; c < CHANNELS; c++)
			configOutput(CH1_CLOCK_OUTPUT + c, string::f("Channel %d Clock Output", c + 1));
		configOutput(RUN_OUTPUT, "Run Output");

		for (int c = 0; c < CHANNELS; c++)
			ch[c].prevRatioIdx = defaultRatio[c];
	}

	float knobBpm() {
		float v = params[BPM_PARAM].getValue();
		if (!std::isfinite(v))
			v = 120.f;
		return clampf(v, 30.f, 300.f);
	}

	bool swingCvIsConnected() const { return swingCvConnected; }

	float effectiveSwingFor(int c) {
		float knob = clampf(sanitizef(params[swingParamId(c)].getValue()), 0.f, 0.6f);
		float add = 0.f;
		if (swingCvConnected)
			add = clampf(swingCvVolts / 10.f, -1.f, 1.f) * 0.6f;
		return clampf(knob + add, 0.f, 0.6f);
	}

	bool channelRunOn(int c) {
		return sanitizef(params[runParamId(c)].getValue()) > 0.5f;
	}

	bool ownPatched(int c) {
		return inputs[ownInputId(c)].isConnected();
	}

	// Source index for a channel's own input (channel 1 shares the master source).
	int ownSourceIndex(int c) const { return c; }

	double effectiveBpmFor(int c) {
		if (ownPatched(c) && sources[ownSourceIndex(c)].validNow(time))
			return sources[ownSourceIndex(c)].heldBpm;
		if (inputs[MASTER_CLOCK_INPUT].isConnected() && sources[0].validNow(time))
			return sources[0].heldBpm;
		return knobBpm();
	}

	bool isNoClock(int c) {
		if (ownPatched(c))
			return !sources[ownSourceIndex(c)].validNow(time);
		if (inputs[MASTER_CLOCK_INPUT].isConnected())
			return !sources[0].validNow(time);
		return false;
	}

	bool isStoppedFor(int c) {
		return !runningNow || !channelRunOn(c);
	}

	// Effective source period (seconds) for scheduling: raw measured
	// interval when valid, otherwise the fallback period.
	double sourcePeriodFor(int c) {
		if (ownPatched(c)) {
			const SourceState& s = sources[ownSourceIndex(c)];
			if (s.justMeasured && s.lastInterval > 0.0)
				return s.lastInterval;
			if (s.validNow(time))
				return s.lastInterval;
			return 60.0 / effectiveBpmFor(c);
		}
		if (inputs[MASTER_CLOCK_INPUT].isConnected()) {
			const SourceState& s = sources[0];
			if (s.justMeasured && s.lastInterval > 0.0)
				return s.lastInterval;
			if (s.validNow(time))
				return s.lastInterval;
			return 60.0 / effectiveBpmFor(c);
		}
		return 60.0 / knobBpm();
	}

	void clearAllRuntime() {
		for (int c = 0; c < CHANNELS; c++) {
			ChannelState& s = ch[c];
			s.counter = 0;
			s.elapsed = 0.0;
			s.predicted = 0.0;
			s.nextSub = 1;
			s.multCount = 1;
			s.parityDelayed = false;
			s.pendingHead = 0;
			s.pendingCount = 0;
			s.pulseTimer = 0.f;
			s.prevRatioIdx = -1;
			s.prevOwnPatched = ownPatched(c);
			s.prevRunOn = channelRunOn(c);
		}
		for (int i = 0; i < CHANNELS; i++)
			sources[i].clear();
		internalPhase = 0.0;
		prevMasterPatched = inputs[MASTER_CLOCK_INPUT].isConnected();
	}

	void onReset() override {
		Module::onReset();
		clearAllRuntime();
		runningNow = true;
		prevRunning = true;
	}

	void dataFromJson(json_t* rootJ) override {
		(void) rootJ;
		// No custom state is saved; clear runtime state so patch load and
		// Rack preset application both restart from a clean downbeat.
		clearAllRuntime();
		runningNow = true;
		prevRunning = true;
	}

	void updateSource(SourceState& s, bool edge) {
		if (!edge)
			return;
		s.justMeasured = false;
		if (s.hasEdge) {
			double interval = time - s.lastEdgeTime;
			if (interval > 0.0) {
				if (s.lastInterval > 0.0 && interval > 2.0 * s.lastInterval) {
					// Gap interval discarded: stays invalid until the next edge.
					s.valid = false;
				}
				else {
					s.lastInterval = interval;
					s.heldBpm = clampf((float) (60.0 / interval), 30.f, 300.f);
					s.valid = true;
					s.justMeasured = true;
				}
			}
		}
		s.lastEdgeTime = time;
		s.hasEdge = true;
	}

	void enqueueDelayed(ChannelState& s, float delaySeconds) {
		if (s.pendingCount >= ChannelState::PENDING_MAX)
			return; // fixed queue full: drop the newest delayed pulse (steady state holds at most one)
		s.pending[(s.pendingHead + s.pendingCount) % ChannelState::PENDING_MAX] = delaySeconds;
		s.pendingCount++;
	}

	void schedulePulse(int c, double outputPeriod) {
		ChannelState& s = ch[c];
		bool delayed = s.parityDelayed;
		s.parityDelayed = !s.parityDelayed;
		if (!delayed) {
			if (channelRunOn(c))
				s.pulseTimer = PULSE_SECONDS;
			return;
		}
		float delay = effectiveSwingFor(c) * (float) outputPeriod;
		if (delay <= 0.f) {
			if (channelRunOn(c))
				s.pulseTimer = PULSE_SECONDS;
			return;
		}
		enqueueDelayed(s, delay);
	}

	void process(const ProcessArgs& args) override {
		time += (double) args.sampleTime;

		swingCvConnected = inputs[SWING_CV_INPUT].isConnected();
		swingCvVolts = swingCvConnected ? sanitizef(inputs[SWING_CV_INPUT].getVoltage(0)) : 0.f;

		// Step 1: sample Run and Reset before everything else; consume all
		// edge detectors every sample.
		bool transportRun = inputs[RUN_INPUT].isConnected()
			? (sanitizef(inputs[RUN_INPUT].getVoltage(0)) >= 1.f)
			: (sanitizef(params[RUN_PARAM].getValue()) > 0.5f);
		// Free Run (default On): the clock engine always runs, like a plain
		// BPM clock. Run switch/input then only affect nothing but the Run
		// Output indicator; per-channel Run switches still mute channels.
		bool freeRun = sanitizef(params[FREE_RUN_PARAM].getValue()) > 0.5f;
		bool running = freeRun || transportRun;
		runningNow = running;
		bool resetEdge = resetTrigger.process(sanitizef(inputs[RESET_INPUT].getVoltage(0)));
		bool masterPatched = inputs[MASTER_CLOCK_INPUT].isConnected();
		bool masterEdge = masterTrigger.process(sanitizef(inputs[MASTER_CLOCK_INPUT].getVoltage(0)));
		bool ownEdge[CHANNELS] = {};
		for (int c = 1; c < CHANNELS; c++)
			ownEdge[c] = ownTriggers[c].process(sanitizef(inputs[ownInputId(c)].getVoltage(0)));

		if (resetEdge)
			clearAllRuntime();

		for (int i = 0; i < CHANNELS; i++)
			sources[i].justMeasured = false;

		if (!running) {
			if (prevRunning) {
				for (int c = 0; c < CHANNELS; c++)
					ch[c].pulseTimer = 0.f;
			}
			prevRunning = false;
			for (int c = 0; c < CHANNELS; c++) {
				outputs[CH1_CLOCK_OUTPUT + c].setVoltage(0.f);
				ch[c].prevRunOn = channelRunOn(c);
			}
			outputs[RUN_OUTPUT].setVoltage(0.f);
			return;
		}
		prevRunning = true;

		// Step 2: internal BPM clock (frozen while Master is patched).
		bool internalEdge = false;
		float bpm = knobBpm();
		if (!masterPatched) {
			internalPhase += (double) args.sampleTime * (double) bpm / 60.0;
			if (internalPhase >= 1.0) {
				internalPhase -= 1.0;
				internalEdge = true;
				SourceState& ms = sources[0];
				ms.lastInterval = 60.0 / (double) bpm;
				ms.heldBpm = bpm;
				ms.valid = true;
				ms.justMeasured = true;
				ms.lastEdgeTime = time;
				ms.hasEdge = true;
			}
		}

		// Tempo source measurement (once per source per sample).
		if (masterPatched && masterEdge)
			updateSource(sources[0], true);
		for (int c = 1; c < CHANNELS; c++) {
			if (ownPatched(c) && ownEdge[c])
				updateSource(sources[c], true);
		}

		bool masterPatchChanged = (masterPatched != prevMasterPatched);

		// Steps 3-7 per channel.
		for (int c = 0; c < CHANNELS; c++) {
			ChannelState& s = ch[c];
			bool thisOwnPatched = ownPatched(c);
			bool runOn = channelRunOn(c);
			int idx = clampi((int) std::round(sanitizef(params[ratioParamId(c)].getValue())), 0, 8);

			// Mode switch: leaving multiplier mode discards subdivision phase.
			if (s.prevRatioIdx >= 0 && isDivider(s.prevRatioIdx) != isDivider(idx) && !isDivider(s.prevRatioIdx)) {
				s.elapsed = 0.0;
				s.predicted = 0.0;
				s.nextSub = 1;
			}
			s.prevRatioIdx = idx;

			// Source patch/unpatch (own input, or master for following channels):
			// cancel pending subdivisions; counter, parity, and swing queue survive.
			bool sourceChanged = (thisOwnPatched != s.prevOwnPatched) || (!thisOwnPatched && masterPatchChanged);
			if (sourceChanged) {
				s.elapsed = 0.0;
				s.predicted = 0.0;
				s.nextSub = 1;
				if (thisOwnPatched && c > 0)
					sources[c].clear();
				if (c == 0 && masterPatchChanged)
					sources[0].clear();
			}
			s.prevOwnPatched = thisOwnPatched;

			// Per-channel Run off mid-pulse cancels the active pulse.
			if (s.prevRunOn && !runOn)
				s.pulseTimer = 0.f;
			s.prevRunOn = runOn;

			// Advance pending swing-delayed queue entries that existed at
			// sample start; fire those falling due (dropped if channel off).
			int pendingAtStart = s.pendingCount;
			for (int i = 0; i < pendingAtStart; i++) {
				int slot = (s.pendingHead + i) % ChannelState::PENDING_MAX;
				s.pending[slot] -= args.sampleTime;
			}
			while (s.pendingCount > 0 && s.pending[s.pendingHead] <= 0.f) {
				s.pendingHead = (s.pendingHead + 1) % ChannelState::PENDING_MAX;
				s.pendingCount--;
				if (runOn)
					s.pulseTimer = PULSE_SECONDS;
			}

			bool edge = thisOwnPatched ? (c == 0 ? masterEdge : ownEdge[c])
				: (masterPatched ? masterEdge : internalEdge);

			if (edge) {
				if (isDivider(idx)) {
					int div = divisorOf(idx);
					if (s.counter % div == 0) {
						double period = sourcePeriodFor(c) * (double) div;
						schedulePulse(c, period);
					}
					s.counter++;
				}
				else {
					s.multCount = multiplierOf(idx);
					s.elapsed = 0.0;
					s.nextSub = 1;
					s.predicted = sourcePeriodFor(c);
					schedulePulse(c, s.predicted / (double) s.multCount);
					// Subdivisions land at k/multCount for k = 1..multCount-1
					// after the edge pulse (k = 0). Starting at 2 skipped the
					// first subdivision, so x2 emitted one pulse per period.
					s.nextSub = 1;
				}
			}
			else if (!isDivider(idx) && s.predicted > 0.0 && s.nextSub < s.multCount) {
				s.elapsed += (double) args.sampleTime;
				while (s.nextSub < s.multCount
					&& s.elapsed >= s.predicted * (double) s.nextSub / (double) s.multCount) {
					schedulePulse(c, s.predicted / (double) s.multCount);
					s.nextSub++;
				}
			}

			// Emit fixed 5 ms pulse.
			if (s.pulseTimer > 0.f) {
				outputs[CH1_CLOCK_OUTPUT + c].setVoltage(PULSE_VOLTS);
				s.pulseTimer -= args.sampleTime;
				if (s.pulseTimer < 0.f)
					s.pulseTimer = 0.f;
			}
			else {
				outputs[CH1_CLOCK_OUTPUT + c].setVoltage(0.f);
			}
		}

		outputs[RUN_OUTPUT].setVoltage(10.f);
		prevMasterPatched = masterPatched;
	}
};

struct ClockStepWidget : ModuleWidget {
	ClockStepWidget(ClockStep* module) {
		setModule(module);
		setPanel(createPanel(asset::plugin(pluginInstance, "res/ClockStep.svg")));

		addChild(createWidget<ScrewSilver>(Vec(RACK_GRID_WIDTH, 0)));
		addChild(createWidget<ScrewSilver>(Vec(box.size.x - 2 * RACK_GRID_WIDTH, 0)));
		addChild(createWidget<ScrewSilver>(Vec(RACK_GRID_WIDTH, RACK_GRID_HEIGHT - RACK_GRID_WIDTH)));
		addChild(createWidget<ScrewSilver>(Vec(box.size.x - 2 * RACK_GRID_WIDTH, RACK_GRID_HEIGHT - RACK_GRID_WIDTH)));

		// Master section (first band: BPM, Swing CV, Reset, Run, Run In)
		float my = 30.f;
		addParam(createParamCentered<RoundBlackSnapKnob>(Vec(30.f, my), module, ClockStep::BPM_PARAM));
		addInput(createInputCentered<PJ301MPort>(Vec(68.f, my), module, ClockStep::SWING_CV_INPUT));
		addInput(createInputCentered<PJ301MPort>(Vec(106.f, my), module, ClockStep::RESET_INPUT));
		addParam(createParamCentered<CKSS>(Vec(144.f, my), module, ClockStep::RUN_PARAM));
		addInput(createInputCentered<PJ301MPort>(Vec(182.f, my), module, ClockStep::RUN_INPUT));
		addOutput(createOutputCentered<PJ301MPort>(Vec(220.f, my), module, ClockStep::RUN_OUTPUT));
		addParam(createParamCentered<CKSS>(Vec(258.f, my), module, ClockStep::FREE_RUN_PARAM));

		// Channels 1-8 complete per row (tab order)
		for (int c = 0; c < ClockStep::CHANNELS; c++) {
			float y = 68.f + c * 38.f;
			addInput(createInputCentered<PJ301MPort>(Vec(26.f, y), module, c == 0 ? ClockStep::MASTER_CLOCK_INPUT : ClockStep::CH2_CLOCK_INPUT + (c - 1)));
			addParam(createParamCentered<RoundBlackSnapKnob>(Vec(76.f, y), module, ClockStep::CH1_RATIO_PARAM + c * 3));
			addParam(createParamCentered<RoundBlackKnob>(Vec(126.f, y), module, ClockStep::CH1_SWING_PARAM + c * 3));
			addParam(createParamCentered<CKSS>(Vec(176.f, y), module, ClockStep::CH1_RUN_PARAM + c * 3));
			addOutput(createOutputCentered<PJ301MPort>(Vec(226.f, y), module, ClockStep::CH1_CLOCK_OUTPUT + c));
		}

	}

	void appendContextMenu(Menu* menu) override {
		ClockStep* m = dynamic_cast<ClockStep*>(module);
		if (!m)
			return;
		menu->addChild(new MenuSeparator);
		menu->addChild(createMenuItem("Reset module to defaults", "", [=]() {
			json_t* oldJ = m->toJson();
			m->onReset();
			history::ModuleChange* h = new history::ModuleChange;
			h->moduleId = m->id;
			h->oldModuleJ = oldJ;
			h->newModuleJ = m->toJson();
			APP->history->push(h);
		}));
	}
};

Model* modelClockStep = createModel<ClockStep, ClockStepWidget>("ClockStep");
