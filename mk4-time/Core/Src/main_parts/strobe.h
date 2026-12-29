// main_parts/strobe.h — the strobe on the small digits: its stations, the step at every millisecond boundary, the gate the numerals are painted through.
// A section of main.c, included there once and in order (the list is in main.c). It is not a header:
// it defines code and state, relies on everything main.c declares above it, and must not be included
// anywhere else. main_parts/README.md says why this is one translation unit.

// The strobe lights the tenths, hundredths and thousandths for one millisecond in every N and leaves them
// dark for the rest. Where N matches the pace of a digit, that digit stands still; a little off, and it
// counts slowly up or down. It is made in the 1 ms tick: the scan, its timers and its DMA are not touched.
//
// The period runs on the crystal's own cycle counter, which nothing corrects, and the digits run on GPS.
// A digit that leaves its place at a station that should stand still is the crystal drifting against GPS.
#define STROBE_STATIONS 17
#define STROBE_FIRST    2              // `10.00`: where the editor opens
#define STROBE_AGAIN    7              // `111`: starts again in every second
#define STROBE_DASH     0b01000000     // what setPrecision writes into a place it will not show

// The stations, shortest period first. A label is the time between flashes in milliseconds, as the date row
// shows it; from `100` up it is also the step that the digits take. The periods are in cycles of the 80 MHz
// counter. A station's first flash waits until so many counters read 0: the ms; the ms and cs; the ms, cs
// and ds.
static const char *const strobe_labels[STROBE_STATIONS] = {
  "9.90", "9.99", "10.00", "10.01", "10.10", "100",
  "101", "111", "125", "200", "250", "900", "999", "1000", "1001", "1100", "1111"
};
static const uint32_t strobe_periods[STROBE_STATIONS] = {
  792000, 799200, 800000, 800800, 808000, 8000000,
  8080000, 8880000, 10000000, 16000000, 20000000, 72000000, 79920000, 80000000, 80080000, 88000000, 88880000
};
static const uint8_t strobe_zeros_of[STROBE_STATIONS] = {
  1, 1, 1, 1, 1, 2,
  3, 3, 3, 3, 3, 3, 3, 3, 3, 3, 3
};

static volatile uint8_t  strobe_on = 0;            // the one byte every boundary tests
static volatile uint8_t  strobe_gate = 0xFF;       // 0xFF or 0; 0xFF whenever the strobe is off
static volatile uint8_t  strobe_request = 0;       // main loop to step: 0 none, 1 + station start, 0xFF stop
static uint8_t           strobe_station = 0xFF;    // main loop only: the station asked for, 0xFF none
static volatile uint16_t strobe_sweeps[3][8];      // [tenths, hundredths, thousandths][lit segments]: bit k = sweep k, the form of segbal_lit_c

// The step's own. SysTick and the PPS edge have one priority, so no step runs inside another.
static uint32_t strobe_period = 0;                 // 0: off
static uint32_t strobe_acc, strobe_last;           // cycles since the last flash; the counter at the last boundary
static uint8_t  strobe_zeros, strobe_waiting;      // how many counters must read 0 for the first flash; it has not come yet
static uint8_t  strobe_again;                      // the station is `111`

#define STROBE_HALF_TICK 40000u

// The main loop asks and the next boundary acts, so the step never sees half a station and no interrupt is
// masked. The request is written before strobe_on: a step that runs has something to do. The table of sweeps is
// filled before both: the first flash can come before the main loop's next refill.
SMALL_CODE void strobe_start(uint32_t station){
  segbal_strobe_sweeps();
  strobe_station = (uint8_t)station;
  strobe_request = (uint8_t)(1 + station);
  strobe_on = 1;
}

SMALL_CODE void strobe_stop(void){
  strobe_station = 0xFF;
  if (strobe_on) strobe_request = 0xFF;
}

// One millisecond boundary, a SysTick tick or a PPS edge, with the counters at their new value and the
// numerals not yet painted. An edge says so itself (edge = 1): it is .000, and its handler sets the
// counters only afterwards.
//  - A station starts half a tick into its period. The decision then falls in the middle of a tick, as far
//    as it can be from where the jitter of a handler's start could flip it.
//  - A gap that leaves two periods due (the processor held up) starts the station again from its zeros.
//    There is never a burst of flashes to make up for lost ones.
//  - At the top of the second a tick and the edge can be microseconds apart, in either order. A flash ends at
//    the first boundary that comes at least half a tick after the one before it, so the second of two close
//    boundaries neither cuts it short nor loses it.
//  - 1000 is not a multiple of 111, so `111` starts again in every second: from .990 on it waits for .000. It
//    goes by the count and not by the edge. With ms_align off the count can be a millisecond ahead, and a
//    station that starts at the edge then shows 001 112 223. It waits whether a flash is due or not: an edge in
//    the middle of the count, when GPS is found again, costs the figure no more than the rest of that second.
static __attribute__((noinline)) void strobe_boundary(uint32_t edge){
  uint8_t request = strobe_request;
  if (request) {
    strobe_request = 0;
    if (request == 0xFF) {
      strobe_period = 0;
      strobe_gate = 0xFF;
      strobe_on = 0;
      return;
    }
    strobe_period  = strobe_periods[request - 1];
    strobe_zeros   = strobe_zeros_of[request - 1];
    strobe_again   = (request - 1 == STROBE_AGAIN);
    strobe_waiting = 1;
  }

  uint32_t now = DWT->CYCCNT, d = now - strobe_last;
  strobe_last = now;

  if (strobe_again && decisec == 9 && centisec == 9) strobe_waiting = 1;
  if (strobe_waiting) {
    if (edge || (millisec == 0 && (strobe_zeros < 2 || centisec == 0) && (strobe_zeros < 3 || decisec == 0))) {
      strobe_waiting = 0;
      strobe_acc = STROBE_HALF_TICK;
      strobe_gate = 0xFF;
    } else {
      strobe_gate = 0;
    }
    return;
  }
  strobe_acc += d;
  if (strobe_acc >= 2 * strobe_period) {
    strobe_waiting = 1;
    strobe_gate = 0;
  } else if (strobe_acc >= strobe_period) {
    strobe_acc -= strobe_period;
    strobe_gate = 0xFF;
  } else if (d >= STROBE_HALF_TICK) {
    strobe_gate = 0;
  }
}

static inline void strobe_step(uint32_t edge){
  if (strobe_on) strobe_boundary(edge);
}

// A numeral on its way into buffer_c[1..3].low: itself in a lit millisecond, nothing in a dark one.
#define STROBE_LIT(seg) ((uint8_t)((seg) & strobe_gate))

// The same at a PPS edge, whose handlers paint all three places. A place that may not be shown holds a dash,
// which PendSV puts back microseconds after a numeral painted over it. The refresh that follows the edge while
// the strobe is on would hold that numeral in the mirrors for a millisecond, so the dash is then left as it is.
#define STROBE_EDGE(col, seg) do { \
    if (!strobe_on || buffer_c[col].low != STROBE_DASH) buffer_c[col].low = STROBE_LIT(seg); \
  } while (0)
