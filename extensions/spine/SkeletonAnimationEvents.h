#pragma once

#include <spine/SkeletonAnimation.h>

namespace spine::detail {
	// A binding that defers notifications also needs the events for slots
	// whose first listener may be installed before the queue is drained.
	using UnhandledEvent = void (*)(SkeletonAnimation *, EventType, TrackEntry *, Event *);
	SP_API UnhandledEvent exchangeUnhandledEvent(UnhandledEvent listener);
}
