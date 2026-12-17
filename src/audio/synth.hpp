// synth/synth.hpp
#pragma once
#include "fourier.hpp"
#include "raylib.h"
#include <vector>

const float key_ratio = 1.05946309436;
const int key_amount = 88;
const int live_spectrum_window_size = 4096;
const int grain_amount = 20;
const int delay_buffer_size = 96000;
const int reverser_buffer_size = 96000;
const int chorus_buffer_size = 4096;
const int flanger_buffer_size = 4096;
const int max_chorus_voices = 8;
const int max_flanger_stages = 12;
const int max_phaser_stages = 12;

namespace resynth {
	enum EnvelopeStage {
		IDLE,
		ATTACK,
		DECAY,
		SUSTAIN,
		RELEASE

	};
	enum WaveShape {
		SINE,
		SAW,
		SQUARE,
		TRIANGLE
	};
	struct FilterState {
		float lp_last[4] = {};
		float hp_last[4] = {};
		float out_last = 0.0f;
	};
	struct Grain {
		double pos;        // read position in the sample
		int    age;        // samples since birth
		int    life;       // samples it lives for
		bool   active;
	};

	// ---- modulation ---------------------------------------------------
	constexpr int max_lfos = 8;
	constexpr int max_routings = 64;

	// lfo frequency is also modulated, it is accessed by max params + lfo index
	enum ParamId {
		P_LP_CUTOFF, P_HP_CUTOFF, P_RESONANCE,
		P_DRIVE,
		P_DETUNE, P_OSC_MIX, P_OSC_AMP, P_OSC_STEREO,
		P_GRAIN_RATE,
		P_GRAIN_POS, P_GRAIN_POS_SPRAY,
		P_GRAIN_LIFE, P_GRAIN_LIFE_SPRAY,
		P_GRAIN_SHAPE, P_GRAIN_TILT,
		P_GRAIN_AMP, P_GRAIN_STEREO,
		P_SAMPLE_START, P_SAMPLE_LOOP_START, P_SAMPLE_AMP, P_SAMPLE_STEREO,
		P_REVERSER_MIX, P_REVERSER_TIME, P_REVERSER_FEEDBACK, P_REVERSER_STEREO,
		P_DELAY_AMP, P_DELAY_TIME, P_DELAY_FEEDBACK, P_DELAY_STEREO,
		P_REVERB_AMP, P_REVERB_FEEDBACK, P_REVERB_DAMP,
		P_PHASER_AMP, P_PHASER_RATE, P_PHASER_BASE,	P_PHASER_DEPTH,	P_PHASER_STAGES, P_PHASER_FEEDBACK,
		P_CHORUS_AMP, P_CHORUS_RATE, P_CHORUS_DEPTH, P_CHORUS_BASE, P_CHORUS_VOICES,
		P_FLANGER_AMP, P_FLANGER_RATE, P_FLANGER_DEPTH, P_FLANGER_BASE, P_FLANGER_FEEDBACK,
		P_COMPRESSOR_THRESHOLD, P_COMPRESSOR_RATIO, P_COMPRESSOR_ATTACK, P_COMPRESSOR_RELEASE, P_COMPRESSOR_MAKEUP,
		P_AMPLITUDE,
		PARAM_COUNT
	};

	struct Param {
		const char* name = "";
		float base = 0.0f;				// the ui changes this
		float lo = 0.0f, hi = 1.0f;
		float current = 0.0f;			// base + modulation, audio thread reads this
	};

	struct LFO {
		WaveShape shape = SINE;
		float     phase = 0.0f;
		float     value = 0.0f;
	};

	struct Routing {
		int   lfo = -1;                 // -1 = empty slot
		int   param = -1;
		float depth = 0.0f;
	};

	class Key {
	public:
		int idx = -1;
		float frequency = 440.0f;

		// envelope state
		EnvelopeStage stage = IDLE;
		float level = 0.0f;
		bool was_down = false;
		bool is_down = false;
		float adsr_time = 0.0f;
		float release_from = 0.0f;
		float attack_from = 0.0f;

		// granular synthesis state
		Grain grains[grain_amount];
		double grain_spawn_accumulator = 0.0;

		// sample state
		AudioData sample;
		double sample_pos = 0.0;

		// oscillator state
		float phase = 0.0f;
		float phase2 = 0.0f;

		// filter state
		FilterState filter_state_l;
		FilterState filter_state_r;
		float lp_cutoff_adsr_state = 0.0f;
		float hp_cutoff_adsr_state = 0.0f;
		EnvelopeStage lp_cutoff_stage = IDLE;
		EnvelopeStage hp_cutoff_stage = IDLE;
		float lp_cutoff_level = 0.0f;
		float hp_cutoff_level = 0.0f;

		void take_state_from(const Key& o) {
			stage = o.stage;
			level = o.level;
			sample_pos = o.sample_pos;

			phase = o.phase;
			phase2 = o.phase2;

			filter_state_l = o.filter_state_l;
			filter_state_r = o.filter_state_r;


			lp_cutoff_stage = o.lp_cutoff_stage;
			hp_cutoff_stage = o.hp_cutoff_stage;
			lp_cutoff_level = o.lp_cutoff_level;
			hp_cutoff_level = o.hp_cutoff_level;
		}
	};

	class Synth {
	public:
		void Init(int sample_rate = 48000);
		void Shutdown();

		void Render(float* out, int frames);
		void Update();

		float oscillate(float phase, WaveShape shape);
		void envelope(EnvelopeStage& stage, float& level, float attack_step, float decay_step, float sustain_level, float release_step);
		void envelope_bezier(Key& key, float& level, float dt);
		float filter(float in, float lp_coeff, float hp_coeff, FilterState& key);

		void fill_preview_graph(int resolution, int cycles);
		void fill_live_spectrum();

		bool is_any_key_active(int exclude);

		int sample_rate = 48000;
		bool running = false;

		Key keys[key_amount];

		float dbg_lp = 0.0f, dbg_hp = 0.0f;
		float curr_out[live_spectrum_window_size];
		int curr_out_idx = 0;
		Fourier live_spectrum;

		// UI-thread parameters. Read by the audio thread every block.
		float base_frequency = 27.5;
		bool invert = false;
		WaveShape wave_shape = SINE;
		WaveShape wave_shape2 = SAW;

		// modulation parameters
		Param   params[PARAM_COUNT + max_lfos];
		LFO     lfos[max_lfos];
		Routing routings[max_routings];
		int     routing_count = 0;

		void  init_params();
		float param(ParamId id) const { return params[id].current; }
		void  apply_modulation();
		int   find_routing(int lfo, int param) const;
		void  set_routing(int lfo, int param, float depth);

		float chorus_read(float delay_seconds, int ch);
		float flanger_read(float delay_seconds, int ch);

		// dB parameters
		float peak_follower = 0.0f;
		float db = 0.0f;
		float gain_reduction_db = 0.0f;

		// effect parameters
		//phaser
		float phaser_l[max_flanger_stages * 2] = {};
		float phaser_r[max_flanger_stages * 2] = {};
		float phaser_phase = 0.0f;
		float phaser_fb_l = 0.0f;
		float phaser_fb_r = 0.0f;

		//chorus
		float chorus_buffer[chorus_buffer_size * 2];
		int chorus_pos = 0;
		float chorus_phase = 0.0f;

		//flanger
		float flanger_buffer[flanger_buffer_size * 2];
		int flanger_pos = 0;
		float flanger_phase = 0.0f;

		//reverser
		float reverser_buffer[2][reverser_buffer_size * 2];
		int reverser_ab = 0;
		int reverser_buffer_write_pos = 0;

		//delay
		float delay_buffer[delay_buffer_size];
		int delay_buffer_pos = 0.0f;

		//drive
		bool drive_enabled = false;
		bool drive_before_filter = true;

		//reverb
		float comb_buf_l[4][2000];
		int   comb_pos_l[4];
		float comb_store_l[4];
		float allpass_buf_l[2][600];
		int   allpass_pos_l[2];

		float comb_buf_r[4][2000];
		int   comb_pos_r[4];
		float comb_store_r[4];
		float allpass_buf_r[2][600];
		int   allpass_pos_r[2];

		// sample parameters
		void load_sample_into_keys();
		AudioData sample;
		int sample_root_key = 27;
		bool sample_loop = false;
		float sample_loop_fade = false;
		float sample_loop_fade_length = 1.0f;
		float sample_length = 1.0f;

		// slide parameters
		int sounding_key = -1;
		int slide_start_key = -1;
		bool  slide = false;
		float slide_speed = 0.01f;
		float glide_freq = 440.0f;
		float glide_target = 440.0f;
		float glide_phase = 0.0f;
		std::vector<int> last_keys_pressed;

		// filter parameters
		int poles = 4;
		float attack = 0.01f;
		float decay = 1.0f;
		float sustain = 1.0f;
		float release = 0.1f;
		float env_curve[4] = { 0.5f, 0.5f, 0.5f, 0.5f };

		float lp_attack = 0.0f;
		float lp_decay = 0.0f;
		float lp_sustain = 0.0f;
		float lp_release = 0.0f;
		float lp_env_amount = 0.5f;

		float hp_attack = 0.0f;
		float hp_decay = 0.0f;
		float hp_sustain = 0.0f;
		float hp_release = 0.0f;
		float hp_env_amount = 0.5f;

		std::vector<float> x, y;

	private:
		AudioStream stream{};
	};

}  // namespace resynth