#pragma once

#include	"KinematicAnimatedDefs.h"

namespace animation
{
	enum mix_type
	{
		lerp =0,
		add,
	};

	struct channal_rule
	{
		mix_type intern_;
		mix_type extern_;
	};

	struct channel_def
	{
		float factor;
		channal_rule rule;
	};

	class channels
	{
	public:
		static const u32 max = MAX_CHANNELS;

	private:
		constexpr static const channal_rule rules [ max ] = {{lerp, lerp}, {lerp, lerp}, {lerp, add}, {lerp, add}};
		float factors [ max ];
	public:
		channels() {init();}
		void init() {std::fill(factors, factors + max, 1.f);}
		void set_factor(u16 channel, float factor) {
			VERIFY(channel < max);
			factors[channel] = factor;
		}
	public:

		inline const channal_rule& rule(u16 channel)
		{
			return rules[channel];
		}

		inline void get_def(u16 channel, channel_def& def)
		{
			VERIFY(channel < max);
			def.rule = rules[channel];
			def.factor = factors[channel];
		}
	};
};




