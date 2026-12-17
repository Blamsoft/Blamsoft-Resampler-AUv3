#include "kiss_fft.h"
#include "JukeboxTypes.h"

#define PI 3.14159265358979323846
#define SAMPLES_PER_ZERO_CROSSING 512
#define KAISER_BETA 2
#define NUMBER_OF_PIRP_SETTINGS 6
#define NUMBER_OF_CCRMA_SETTINGS 6
#define MAX_NUMBER_OF_ZERO_CROSSINGS NUMBER_OF_CCRMA_SETTINGS
#define MIN_DOWNSAMPLE_RATE 100
#define MAX_DOWNSAMPLE_RATE 44100
#define RATE_VALUE_CONSTANT 8.7846348455575205777914165223737
#define MAX_SYSTEM_SAMPLE_RATE 192000
#define BUFFER_SIZE 2*MAX_NUMBER_OF_ZERO_CROSSINGS*MAX_SYSTEM_SAMPLE_RATE/MIN_DOWNSAMPLE_RATE
#define BATCH_SIZE 64
#define MAX_ORDER 10
#define MIN_QUANTIZE_DEPTH 2.5
#define MAX_QUANTIZE_DEPTH 16
#define DEPTH_VALUE_CONSTANT 2.6780719051126376521296805705106
#define QUANTIZATION_WINDOW_SIZE 4*BATCH_SIZE
#define KISS_FFT_CPX_SIZE 8*BATCH_SIZE
#define NUM_PITCH_PEAKS 1
#define INTERNAL_SAMPLE_RATE 48000
#define COS_TABLE_SIZE 0
#define ROUTE_PRE 0
#define ROUTE_MID 1
#define ROUTE_POST 2

enum channels {
	left_channel,
	right_channel,
	number_of_channels,
};

enum resample_type {
	in,
	down,
	up,
	out,
	number_of_types,
};

typedef struct peak {
	int bin;
	double r;
	double i;
} peak_t;

typedef struct peak_node {
	int bin;
	double r;
	struct peak_node *next;
} peak_node_t;

class circular_buffer_t {
private:
	TJBox_AudioSample *samples;
	int head;
	int tail;

public:
	circular_buffer_t(void);
	~circular_buffer_t();
	circular_buffer_t(const circular_buffer_t&) = delete;
	circular_buffer_t& operator=(const circular_buffer_t&) = delete;
	void pushSample(TJBox_AudioSample sample);
	TJBox_AudioSample popSample();
	TJBox_AudioSample readSample(int i);
	void writeSample(int i, TJBox_AudioSample sample);
	void moveTail(int i);
	bool isEmpty();
	int offset();
	void clear();
	void sync();
};

class pole_t {
private:
	double y_n_1;
public:
	pole_t(void) : y_n_1(0.0) {
	}
	pole_t(double y_n_1_init) : y_n_1(y_n_1_init) {
	}
	inline double tick(int system_sample_rate, double x_n, double p) {
		double b0 = (44100.0/system_sample_rate)*(1.0 - p);
		double a1 = b0 - 1.0;
		double y_n = b0*x_n - a1*y_n_1;
		y_n_1 = y_n;
		return y_n;
	}
};

class lowpass_t {
private:
	double x_1, x_2, x_3, x_4, x_5;
	double y_1, y_2, y_3, y_4, y_5;
	pole_t *fc_pole;
public:
	lowpass_t(void) : x_1(0.0), x_2(0.0), x_3(0.0), x_4(0.0), x_5(0.0),
					  y_1(0.0), y_2(0.0), y_3(0.0), y_4(0.0), y_5(0.0) {
		fc_pole = new pole_t();
	}
	~lowpass_t() {
		delete fc_pole;
	}
	void reset(void) {
		x_1 = x_2 = x_3 = x_4 = x_5 = 0.0;
		y_1 = y_2 = y_3 = y_4 = y_5 = 0.0;
	}
	void tick(int system_sample_rate, circular_buffer_t *samples, int order, double fc) {
		if (fc > 20000) {
			fc = 20000;
		}
		if (fc < 20) {
			fc = 20;
		}
		fc = fc_pole->tick(system_sample_rate, fc, 0.9);
		double opt = tan(PI/2 - PI*fc/system_sample_rate); // cot(PI*fc/system_sample_rate)
		if (order == 1) {
			// 1 Pole Lowpass
			double a[2];
			a[0] = -opt - 1;
			a[1] = (opt - 1)/a[0];
			double b[2];
			b[0] = -1/a[0];
			b[1] = -1/a[0];

			int offset = samples->offset();
			for (int i = 0; i < offset; i++) {
				double x_0 = samples->readSample(i);
				double middle = b[0]*x_0 + b[1]*x_1;
				double y_0 = middle - a[1]*y_1;
				samples->writeSample(i, (TJBox_AudioSample)y_0);
				x_1 = x_0;
				y_1 = y_0;
			}
		}
		else if (order == 2) {
			// 2 Pole Lowpass
			double a[3];
			a[0] = opt*opt + 2*opt + 1;
			a[1] = (2 - 2*opt*opt)/a[0];
			a[2] = (opt*opt - 2*opt + 1)/a[0];
			double b[3];
			b[0] = 1/a[0];
			b[1] = 2/a[0];
			b[2] = 1/a[0];

			int offset = samples->offset();
			for (int i = 0; i < offset; i++) {
				double x_0 = samples->readSample(i);
				double middle = b[0]*x_0 + b[1]*x_1 + b[2]*x_2;
				double y_0 = middle - a[1]*y_1 - a[2]*y_2;
				samples->writeSample(i, (TJBox_AudioSample)y_0);
				x_2 = x_1; x_1 = x_0;
				y_2 = y_1; y_1 = y_0;
			}
		}
		else if (order == 3) {
			// 3 Pole Lowpass
			double a[4];
			a[0] = -opt*opt*opt - 3*opt*opt - 3*opt - 1;
			a[1] = (3*opt*opt*opt + 3*opt*opt - 3*opt - 3)/a[0];
			a[2] = (-3*opt*opt*opt + 3*opt*opt + 3*opt - 3)/a[0];
			a[3] = (opt*opt*opt - 3*opt*opt + 3*opt - 1)/a[0];
			double b[4];
			b[0] = -1/a[0];
			b[1] = -3/a[0];
			b[2] = -3/a[0];
			b[3] = -1/a[0];

			int offset = samples->offset();
			for (int i = 0; i < offset; i++) {
				double x_0 = samples->readSample(i);
				double middle = b[0]*x_0 + b[1]*x_1 + b[2]*x_2 + b[3]*x_3;
				double y_0 = middle - a[1]*y_1 - a[2]*y_2 - a[3]*y_3;
				samples->writeSample(i, (TJBox_AudioSample)y_0);
				x_3 = x_2; x_2 = x_1; x_1 = x_0;
				y_3 = y_2; y_2 = y_1; y_1 = y_0;
			}
		}
		else if (order == 4) {
			// 4 Pole Lowpass
			double a[5];
			a[0] = opt*opt*opt*opt + 4*opt*opt*opt + 6*opt*opt + 4*opt + 1;
			a[1] = (-4*opt*opt*opt*opt - 8*opt*opt*opt + 8*opt + 4)/a[0];
			a[2] = (6*opt*opt*opt*opt - 12*opt*opt + 6)/a[0];
			a[3] = (-4*opt*opt*opt*opt + 8*opt*opt*opt - 8*opt + 4)/a[0];
			a[4] = (opt*opt*opt*opt - 4*opt*opt*opt + 6*opt*opt - 4*opt + 1)/a[0];
			double b[5];
			b[0] = 1/a[0];
			b[1] = 4/a[0];
			b[2] = 6/a[0];
			b[3] = 4/a[0];
			b[4] = 1/a[0];

			int offset = samples->offset();
			for (int i = 0; i < offset; i++) {
				double x_0 = samples->readSample(i);
				double middle = b[0]*x_0 + b[1]*x_1 + b[2]*x_2 + b[3]*x_3 + b[4]*x_4;
				double y_0 = middle - a[1]*y_1 - a[2]*y_2 - a[3]*y_3 - a[4]*y_4;
				samples->writeSample(i, (TJBox_AudioSample)y_0);
				x_4 = x_3; x_3 = x_2; x_2 = x_1; x_1 = x_0;
				y_4 = y_3; y_3 = y_2; y_2 = y_1; y_1 = y_0;
			}
		}
		else if (order == 5) {
			// 5 Pole Lowpass
			double a[6];
			a[0] = -opt*opt*opt*opt*opt - 5*opt*opt*opt*opt - 10*opt*opt*opt - 10*opt*opt- 5*opt - 1;
			a[1] = (5*opt*opt*opt*opt*opt + 15*opt*opt*opt*opt + 10*opt*opt*opt - 10*opt*opt - 15*opt - 5)/a[0];
			a[2] = (-10*opt*opt*opt*opt*opt - 10*opt*opt*opt*opt + 20*opt*opt*opt + 20*opt*opt - 10*opt - 10)/a[0];
			a[3] = (10*opt*opt*opt*opt*opt - 10*opt*opt*opt*opt - 20*opt*opt*opt + 20*opt*opt + 10*opt - 10)/a[0];
			a[4] = (-5*opt*opt*opt*opt*opt + 15*opt*opt*opt*opt - 10*opt*opt*opt - 10*opt*opt + 15*opt - 5)/a[0];
			a[5] = (opt*opt*opt*opt*opt - 5*opt*opt*opt*opt  + 10*opt*opt*opt - 10*opt*opt + 5*opt - 1)/a[0];
			double b[6];
			b[0] = -1/a[0];
			b[1] = -5/a[0];
			b[2] = -10/a[0];
			b[3] = -10/a[0];
			b[4] = -5/a[0];
			b[5] = -1/a[0];

			int offset = samples->offset();
			for (int i = 0; i < offset; i++) {
				double x_0 = samples->readSample(i);
				double middle = b[0]*x_0 + b[1]*x_1 + b[2]*x_2 + b[3]*x_3 + b[4]*x_4 + b[5]*x_5;
				double y_0 = middle - a[1]*y_1 - a[2]*y_2 - a[3]*y_3 - a[4]*y_4 - a[5]*y_5;
				samples->writeSample(i, (TJBox_AudioSample)y_0);
				x_5 = x_4; x_4 = x_3; x_3 = x_2; x_2 = x_1; x_1 = x_0;
				y_5 = y_4; y_4 = y_3; y_3 = y_2; y_2 = y_1; y_1 = y_0;
			}
		}
	}
};

class dsp_t {
private:
	// calculated values
	double downsample_rate_with_cv_value;
	double quantize_depth_with_cv_value;
	// buffers
	circular_buffer_t *rawInSamples[number_of_channels];
	circular_buffer_t *rawOutSamples[number_of_channels];
	circular_buffer_t *systemInSamples[number_of_channels];
	circular_buffer_t *downSamples[number_of_channels];
	circular_buffer_t *upSamples[number_of_channels];
	circular_buffer_t *quantSamples[number_of_channels];
	circular_buffer_t *pitchSamples[number_of_channels];
	lowpass_t *lowpass[number_of_channels];
	TJBox_AudioSample *quantization_window;
	// persistent counter
	double index_double[number_of_channels][number_of_types];
	// windowed sinc
	double *h[NUMBER_OF_CCRMA_SETTINGS];
	// leaky integrator
	double volume[number_of_channels];
	double volume_prev[number_of_channels];
	double pitch[number_of_channels];
	double pitch_prev[number_of_channels];
	// complex fft
	kiss_fft_cpx *cpx_in;
    kiss_fft_cpx *cpx_out;
    kiss_fft_cfg fft_cfg_1x;
	kiss_fft_cfg ifft_cfg_1x;
	kiss_fft_cfg fft_cfg_2x;
	kiss_fft_cfg ifft_cfg_2x;
    kiss_fft_cfg fft_cfg_4x;
	kiss_fft_cfg ifft_cfg_4x;
    kiss_fft_cfg fft_cfg_8x;
	kiss_fft_cfg ifft_cfg_8x;
	// peaks
	peak_t peaks[QUANTIZATION_WINDOW_SIZE];
	peak_node_t peaks_list[NUM_PITCH_PEAKS];
	peak_node_t *lowest_peak;
	// silence detection
	bool active[number_of_channels];
	bool output_silent[number_of_channels];
	bool volEnable;
	bool pitchEnable;
	// cos, sin
	#if COS_TABLE_SIZE
	double cos_table[COS_TABLE_SIZE];
	#endif
	// functions
	int nirp(circular_buffer_t *input,  
		 circular_buffer_t *output, 
		 int in_size,
		 int out_size,
		 int order,
		 double rho, 
		 int type,
		 bool strict,
		 double *index_double);
	inline double lagrange(double delta, int N, int n);
	int pirp(circular_buffer_t *input,  
			circular_buffer_t *output, 
			int in_size,
			int out_size,
			int order,
			double rho, 
			int type,
			bool strict,
			double *index_double); 
	int ccrma(double output_sample_rate,
			  circular_buffer_t *input,  
			  circular_buffer_t *output, 
			  int in_size,
		      int out_size,
			  int number_of_zero_crossings,
			  double rho, 
			  int type,
			  bool strict,
			  double *index_double);
	void create_window(double *h, int number_of_zero_crossings);
	void create_cos_table(void);
	inline double tcos(double x);
	void clear_buffers(void);
	void sync_buffers(void);
	void clear_counters(void);
	void clear_peaks_list(void);
	void quantize(circular_buffer_t *input, circular_buffer_t *output, int buf_size);
	void midtread(circular_buffer_t *input, circular_buffer_t *output, int buf_size);
	void midtread(TJBox_AudioSample *single, double quantization_depth);
	void midrise(circular_buffer_t *input, circular_buffer_t *output, int buf_size);
	void powlaw(circular_buffer_t *input, circular_buffer_t *output, int buf_size);
	void mulaw(circular_buffer_t *input, circular_buffer_t *output, int buf_size);
	void alaw(circular_buffer_t *input, circular_buffer_t *output, int buf_size);
	void fp(circular_buffer_t *input, circular_buffer_t *output, int buf_size);
	void fftnx(circular_buffer_t *input, circular_buffer_t *output, int buf_size, int batch_mult); 
	void fft_peaks(circular_buffer_t *input, circular_buffer_t *output, int buf_size, int batch_mult);
	void mdctnx(circular_buffer_t *input, circular_buffer_t *output, int buf_size, int batch_mult);
	void mdct_peaks(circular_buffer_t *input, circular_buffer_t *output, int buf_size, int batch_mult);
	void leaky(circular_buffer_t *input, int buf_size, int channel);
	void fundamental(circular_buffer_t *input, int buf_size, int channel);
	void apply_envelopes(void);
	// Interface Data
	class data_t const *const properties;
	class outputs_t *const outputs;
public:
	// Public Interface
	dsp_t(data_t const *const properties_init, outputs_t *const outputs_init);
    ~dsp_t();
	void reset(void);
	void init(dsp_t const *const prev);
	void process(TJBox_AudioSample **input_buffers, TJBox_AudioSample **output_buffers, int batch_size);
	void note(int startIndex, int midiNum, int velocity);
	void transport(double play_position);
};
