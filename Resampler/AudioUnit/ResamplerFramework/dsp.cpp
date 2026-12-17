#include <stdio.h>
#include <math.h>
#include <stdlib.h>
//#include <complex>
#include "outputs.h"
#include "properties.h"
#include "dsp.h"

//using namespace std;

// circular_buffer_t
circular_buffer_t::circular_buffer_t(void) :
	samples(new TJBox_AudioSample[BUFFER_SIZE]),
	head(0),
	tail(0) {
	for (int i = 0; i < BUFFER_SIZE; i++) {
		samples[i] = 0;
	}
}

circular_buffer_t::~circular_buffer_t() {
	delete[] samples;
	samples = 0;
}

inline void circular_buffer_t::pushSample(TJBox_AudioSample sample) {
	samples[head++] = sample;
	if (head >= BUFFER_SIZE) {
		head %= BUFFER_SIZE;
	}
}

inline TJBox_AudioSample circular_buffer_t::popSample(void) {
	TJBox_AudioSample sample = samples[tail++];
	if (tail >= BUFFER_SIZE) {
		tail %= BUFFER_SIZE;
	}
	return sample;
}

inline TJBox_AudioSample circular_buffer_t::readSample(int i) {
	#if BLAM_DEBUG
	if (i >= offset()) {
		WriteDebug("Error! Read overrun, %d, %d\n", i, offset());
	}
	else if (i < -BUFFER_SIZE) {
		WriteDebug("Error! Read underrun, %d\n", i);
	}
	#endif
	i += tail;
	if (i < 0) {
		i += BUFFER_SIZE;
	}
	if (i >= BUFFER_SIZE) {
		i %= BUFFER_SIZE;
	}
	return samples[i];
}

inline void circular_buffer_t::writeSample(int i, TJBox_AudioSample sample) {
	#if BLAM_DEBUG
	if (i >= offset()) {
		WriteDebug("Error! Read overrun, %d, %d\n", i, offset());
	}
	else if (i < -BUFFER_SIZE) {
		WriteDebug("Error! Read underrun, %d\n", i);
	}
	#endif
	i += tail;
	if (i < 0) {
		i += BUFFER_SIZE;
	}
	if (i >= BUFFER_SIZE) {
		i %= BUFFER_SIZE;
	}
	samples[i] = sample;
}

inline void circular_buffer_t::moveTail(int i) {
	tail += i;
	if (tail >= BUFFER_SIZE) {
		tail %= BUFFER_SIZE;
	}
}

inline bool circular_buffer_t::isEmpty(void) {
	return tail == head;
}

inline int circular_buffer_t::offset(void) {
	if (head < tail) {
		return head + BUFFER_SIZE - tail;
	}
	else {
		return head - tail;
	}
}

inline void circular_buffer_t::clear(void) {
	for (int i = 0; i < BUFFER_SIZE; i++) {
		samples[i] = 0;
	}
	head = tail = 0;
}

inline void circular_buffer_t::sync(void) {
	tail = head;
}

// kaiser
static unsigned int factorial(unsigned int x) {
	unsigned int accumulator;
	if (x <= 1) {
		return 1;
	}
	accumulator = x*factorial(x-1);
	return accumulator;
}

static double bessel(double x) {
	double y = 0;
	for (int k = 0; k < 10; k++) {
		y += pow(pow(x/2, k)/factorial((unsigned int)k), 2);
	}
	return y;
}

static double kaiser(int n, int M, double beta) {
	// see sasp/Kaiser_Window.html
	if (n > M/2) {
		return 0.0;
	}
	else {
		return bessel(beta*sqrt(1 - pow(n/(M/2.0), 2)))/bessel(beta);
	}
}

double sinc(double x) {
	if (x == 0) {
		return 1;
	}
	else {
		return sin(PI*x)/(PI*x);
	}
}

void dsp_t::create_cos_table(void) {
	#if COS_TABLE_SIZE
	for (int i = 0; i < COS_TABLE_SIZE; i++) {
		cos_table[i] = cos(i*(2*PI)/(COS_TABLE_SIZE-1));
	}
	#endif
}

void dsp_t::reset(void) {
	clear_buffers();
	clear_counters();
}

void dsp_t::clear_buffers(void) {
	for (int i = 0; i < number_of_channels; i++) {
		rawInSamples[i]->clear();
		systemInSamples[i]->clear();
		downSamples[i]->clear();
		upSamples[i]->clear();
		rawOutSamples[i]->clear();
		quantSamples[i]->clear();
		pitchSamples[i]->clear();
	}
}

void dsp_t::sync_buffers(void) {
	for (int i = 0; i < number_of_channels; i++) {
		rawInSamples[i]->sync();
		systemInSamples[i]->sync();
		downSamples[i]->sync();
		upSamples[i]->sync();
		rawOutSamples[i]->sync();
		quantSamples[i]->sync();
		pitchSamples[i]->sync();
	}
}

void dsp_t::clear_counters(void) {
	for (int i = 0; i < number_of_channels; i++) {
		for (int j = 0; j < number_of_types; j++) {
			index_double[i][j] = 0.0;
		}
	}
}

void dsp_t::create_window(double *h, int number_of_zero_crossings) {
	int h_size = SAMPLES_PER_ZERO_CROSSING*number_of_zero_crossings;
	int M = 2*h_size;
	int j = 0;
	for (double i = 0; i < number_of_zero_crossings; i += 1.0/SAMPLES_PER_ZERO_CROSSING) {
		h[j] = sinc(i)*kaiser(j, M, KAISER_BETA);
		j++;
	}
}

inline int quickFloor(double value) {
	if (value < 0) {
		return (int)value - 1;
	}
	else {
		return (int)value;
	}
}

// Resampler
int dsp_t::ccrma(double output_sample_rate,
			     circular_buffer_t *input,  
				 circular_buffer_t *output, 
				 int in_size,
				 int out_size,
				 int number_of_zero_crossings,
				 double rho, 
				 int type,
				 bool strict,
				 double *index_double) {
	// ccrma.stanford.edu/~jos/resample
	int h_size = SAMPLES_PER_ZERO_CROSSING*number_of_zero_crossings;
	int h_index = number_of_zero_crossings-1;
	// receive the index
	double i_double = *index_double;	
	// rho compensation
	if ((in_size - i_double)*rho <= (out_size - 1) && strict == true) {
		//WriteDebug("Need more samples! %f, %d\n", (in_size - 0.5 - i_double)*rho, out_size);
		rho = (out_size - 0.999)/(in_size - i_double);
	}
	else if ((i_double + out_size/rho - in_size) <= -2 && strict == true) {
		//WriteDebug("Need less samples! %f\n", (i_double + out_size/rho - in_size));
		rho = out_size/(-1.999 - i_double + in_size);
	}
	double B;
	if (output_sample_rate/2 > 20000) {
		B = 2*20000*rho/output_sample_rate;
	}
	else {
		//B = rho;
		B = rho*(2.2 - 1.2*sqrt((double)number_of_zero_crossings/NUMBER_OF_CCRMA_SETTINGS));
	}
	double l_double_incr;
	if (type == down) { // down
		l_double_incr = B*SAMPLES_PER_ZERO_CROSSING;
	}
	else { // up
		l_double_incr = SAMPLES_PER_ZERO_CROSSING;
	}
	// latency calculation
	int k_max;
	if (type == down) { // down
		k_max = (int)ceil(number_of_zero_crossings/B);
	}
	else { // up
		k_max = number_of_zero_crossings;
	}
	// process
	int j = 0;
	while (i_double < in_size && j < out_size) {
		int i_int = quickFloor(i_double);
		double P = i_double - i_int;
		// left side convolution
		double l_double;
		if (type == down) { // down
			double Pp = B*P;
			l_double = Pp*SAMPLES_PER_ZERO_CROSSING;
		}
		else { // up
			l_double = P*SAMPLES_PER_ZERO_CROSSING;
		}
		double sum = 0.0;
		int k = 0;
		while (l_double < h_size) {
			#if BLAM_DEBUG
			if (l_double < 0) {
				WriteDebug("Error: Optimization of floor\n");
			}
			#endif
			int l_int = (int)l_double; // Always positive - floor(l_double);
			double eta = l_double - l_int;
			double diff;
			if (l_int+1 == h_size) {
				diff = -h[h_index][l_int];
			}
			else {
				diff = h[h_index][l_int+1] - h[h_index][l_int];
			}
			#if BLAM_DEBUG
			if (l_int+1 > h_size) {
				WriteDebug("Bad h access: %d\n", l_int+1);
			}
			#endif
			sum += input->readSample(i_int-k-k_max)*(h[h_index][l_int] + eta*diff);
			k++;
			l_double += l_double_incr;
		}
		// right side convolution
		if (type == down) {
			double Pp = B*(1 - P);
			l_double = Pp*SAMPLES_PER_ZERO_CROSSING;
		}
		else { // up
			P = 1 - P;
			l_double = P*SAMPLES_PER_ZERO_CROSSING;
		}
		k = 0;
		while (l_double < h_size) {
			#if BLAM_DEBUG
			if (l_double < 0) {
				WriteDebug("Error: Optimization of floor\n");
			}
			#endif
			int l_int = (int)l_double; // Always positive - floor(l_double);
			double eta = l_double - l_int;
			double diff;
			if (l_int+1 == h_size) {
				diff = -h[h_index][l_int];
			}
			else {
				diff = h[h_index][l_int+1] - h[h_index][l_int];
			}
			#if BLAM_DEBUG
			if (l_int+1 > h_size) {
				WriteDebug("Bad h access: %d\n", l_int+1);
			}
			#endif
			sum += input->readSample(i_int+1+k-k_max)*(h[h_index][l_int] + eta*diff);
			k++;
			l_double += l_double_incr;
		}
		if (type == down) { // down
			output->pushSample((TJBox_AudioSample)(sum*B));
		}
		else { // up
			output->pushSample((TJBox_AudioSample)sum);
		}
		i_double += 1/rho;
		j++;
	}
	i_double -= in_size;
	input->moveTail((int)in_size);
	// store the index
	*index_double = i_double;
	return j;
}

int dsp_t::nirp(circular_buffer_t *input,  
				circular_buffer_t *output, 
				int in_size,
				int out_size,
				int order,
				double rho, 
				int type,
				bool strict,
				double *index_double) {
	// receive the index
	double i_double = *index_double ;
	// process
	int j = 0;
	if (type == down) {
		//WriteDebug("%d\n", i_int);
	}
	while (i_double < in_size && j < out_size) {
		int i_int = quickFloor(i_double);
		output->pushSample(input->readSample(i_int));
		i_double += 1/rho;
		j++;
	}
	while (j < out_size && type == up) {
		// stop gap when knob is moving up
		output->pushSample(input->readSample(-1));
		j++;
	}
	i_double -= in_size;
	input->moveTail(in_size);
	// store the index
	*index_double = i_double ;
	return j;
}

inline double dsp_t::lagrange(double delta, int N, int n) {
	double h = 1.0;
	for (int k = 0; k <= N; k++) {
		if (k != n) {
			h *= (delta-k)/(n-k);
		}
	}
	return h;
}

int dsp_t::pirp(circular_buffer_t *input,  
				circular_buffer_t *output, 
				int in_size,
				int out_size,
				int order,
				double rho, 
				int type,
				bool strict,
				double *index_double) {
	// receive the index
	double i_double = *index_double ;
	// process
	int j = 0;
	//bool print = false;
	double loop_test = 0.0;
	if (order % 2 == 0) { // even order
		loop_test = in_size - 0.5;
	}
	else { // odd order
		loop_test = in_size;
	}
	if ((loop_test - i_double)*rho <= (out_size - 1) && strict == true) {
		//WriteDebug("Need more samples! %f, %d\n", (in_size - 0.5 - i_double)*rho, out_size);
		rho = (out_size - 0.999)/(loop_test - i_double);
	}
	else if ((i_double + out_size/rho - in_size) <= -2 && strict == true) {
		//WriteDebug("Need less samples! %f\n", (i_double + out_size/rho - in_size));
		rho = out_size/(-1.999 - i_double + in_size);
	}
	while (i_double < loop_test && j < out_size) {
		double delta = 0.0;
		int i_int;
		if (order % 2 == 0) { // even order
			i_int = quickFloor(i_double +0.5); // round
			double eta = i_int - i_double ;
			delta = order/2 + eta;
		}
		else { // odd order
			i_int = quickFloor(i_double); // floor
			delta = ceil(order/2.0) - i_double + i_int;
		}
		double out_sample = 0.0;
		double h[MAX_ORDER+1];
		for (int n = 0; n < order+1; n++) {
			h[n] = lagrange(delta, order, n);
			out_sample += input->readSample(i_int-n)*h[n];
		}
		output->pushSample((TJBox_AudioSample)out_sample);
		i_double += 1/rho;
		j++;
		#if BLAM_DEBUG
		if (i_int < -INTERNAL_SAMPLE_RATE/MIN_DOWNSAMPLE_RATE || i_int >= in_size) {
			WriteDebug("Woah! i_int = %d\n", i_int);
		}
		#endif
	}
	while (j < out_size && strict == true) {
		//WriteDebug("Stop Gap! in_size = %d\n", in_size);
		output->pushSample(output->readSample(-1));
		j++;
	}
	i_double -= in_size;
	input->moveTail(in_size);
	// store the index
	*index_double = i_double ;
	return j;
}

// Quantizer
void dsp_t::midtread(circular_buffer_t *input, circular_buffer_t *output, int buf_size) {
	// Midtread Quantizer
	double number_of_levels = pow(2, quantize_depth_with_cv_value);
	double level_size = 2.0/number_of_levels;
	for (int i = 0; i < buf_size; i++) {
		double in_sample = input->popSample();
		//int my_level = (int)floor(in_sample/level_size); // midrise
		int my_level = quickFloor((in_sample + 0.5*level_size)/level_size); // round
		//double out_sample = my_level*level_size + level_size/2; // midrise
		double out_sample = my_level*level_size; // midtread
		#if BLAM_DEBUG
		if (out_sample > 1.0) {
			WriteDebug("Clip positive: %f\n", out_sample);
			out_sample = 1.0;
		}
		else if (out_sample < -1.0) {
			WriteDebug("Clip negative: %f\n", out_sample);
			out_sample = -1.0;
		}
		#endif
		output->pushSample((TJBox_AudioSample)out_sample);
	}
}

inline void dsp_t::midtread(TJBox_AudioSample *single, double quantization_depth) {
	// Midtread Quantizer
	double number_of_levels = pow(2, quantization_depth);
	double level_size = 2.0/number_of_levels;
	double in_sample = *single;
	//int my_level = (int)floor(in_sample/level_size); // midrise
	int my_level = quickFloor((in_sample + 0.5*level_size)/level_size); // round
	//double out_sample = my_level*level_size + level_size/2; // midrise
	double out_sample = my_level*level_size; // midtread
	#if BLAM_DEBUG
	if (out_sample > 1.0) {
		WriteDebug("Clip positive: %f\n", out_sample);
		out_sample = 1.0;
	}
	else if (out_sample < -1.0) {
		WriteDebug("Clip negative: %f\n", out_sample);
		out_sample = -1.0;
	}
	#endif
	*single = (TJBox_AudioSample)out_sample;
}

void dsp_t::midrise(circular_buffer_t *input, circular_buffer_t *output, int buf_size) {
	// Midrise Quantizer
	double number_of_levels = pow(2, quantize_depth_with_cv_value);
	double level_size = 2.0/number_of_levels;
	for (int i = 0; i < buf_size; i++) {
		double in_sample = input->popSample();
		int my_level = quickFloor(in_sample/level_size); // floor
		double out_sample = my_level*level_size + level_size/2; // midrise
		#if BLAM_DEBUG
		if (out_sample > 1.0) {
			WriteDebug("Clip positive: %f\n", out_sample);
			out_sample = 1.0;
		}
		else if (out_sample < -1.0) {
			WriteDebug("Clip negative: %f\n", out_sample);
			out_sample = -1.0;
		}
		#endif
		output->pushSample((TJBox_AudioSample)out_sample);
	}
}

void dsp_t::powlaw(circular_buffer_t *input, circular_buffer_t *output, int buf_size) {
	// Midtread Quantizer
	double number_of_levels = pow(2, quantize_depth_with_cv_value);
	double level_size = 2.0/number_of_levels;
	for (int i = 0; i < buf_size; i++) {
		double in_sample = input->popSample();
		bool sample_neg = in_sample < 0;
		in_sample = fabs(in_sample);
		in_sample = pow(in_sample, 0.75); // power law
		//int my_level = (int)floor(in_sample/level_size); // midrise
		int my_level = (int)((in_sample + 0.5*level_size)/level_size); // Always positive - round
		//double out_sample = my_level*level_size + level_size/2; // midrise
		double out_sample = my_level*level_size; // midtread
		#if BLAM_DEBUG
		if (out_sample > 1.0) {
			WriteDebug("Clip positive: %f\n", out_sample);
			out_sample = 1.0;
		}
		else if (out_sample < -1.0) {
			WriteDebug("Clip negative: %f\n", out_sample);
			out_sample = -1.0;
		}
		#endif
		out_sample = pow(out_sample, (1.0/0.75)); // power law
		if (sample_neg) {
			out_sample *= -1;
		}
		output->pushSample((TJBox_AudioSample)out_sample);
	}
}

void dsp_t::mulaw(circular_buffer_t *input, circular_buffer_t *output, int buf_size) {
	// Midtread Quantizer
	double number_of_levels = pow(2, quantize_depth_with_cv_value);
	double level_size = 2.0/number_of_levels;
	for (int i = 0; i < buf_size; i++) {
		double in_sample = input->popSample();
		bool sample_neg = in_sample < 0;
		in_sample = fabs(in_sample);
		double mu = 255.0;
		in_sample = log(1 + mu*in_sample)/log(1 + mu); // mu law
		//int my_level = (int)floor(in_sample/level_size); // midrise
		int my_level = (int)((in_sample + 0.5*level_size)/level_size); // Always positive - round
		//double out_sample = my_level*level_size + level_size/2; // midrise
		double out_sample = my_level*level_size; // midtread
		#if BLAM_DEBUG
		if (out_sample > 1.0) {
			WriteDebug("Clip positive: %f\n", out_sample);
			out_sample = 1.0;
		}
		else if (out_sample < -1.0) {
			WriteDebug("Clip negative: %f\n", out_sample);
			out_sample = -1.0;
		}
		#endif
		out_sample = (exp(out_sample*log(1 + mu)) - 1)/mu; // mu law
		if (sample_neg) {
			out_sample *= -1;
		}
		output->pushSample((TJBox_AudioSample)out_sample);
	}
}

void dsp_t::alaw(circular_buffer_t *input, circular_buffer_t *output, int buf_size) {
	// Midtread Quantizer
	double number_of_levels = pow(2, quantize_depth_with_cv_value);
	double level_size = 2.0/number_of_levels;
	for (int i = 0; i < buf_size; i++) {
		double in_sample = input->popSample();
		bool sample_neg = in_sample < 0;
		in_sample = fabs(in_sample);
		double a = 87.56;
		bool large_sample = in_sample > (1.0/a);
		if (large_sample) {
			in_sample = (1 + log(a*in_sample))/(1 + log(a)); // a law
		}
		else { // small sample
			in_sample = a*in_sample/(1 + log(a)); // a law
		}
		//int my_level = (int)floor(in_sample/level_size); // midrise
		int my_level = (int)((in_sample + 0.5*level_size)/level_size); // Always positive - round
		//double out_sample = my_level*level_size + level_size/2; // midrise
		double out_sample = my_level*level_size; // midtread
		#if BLAM_DEBUG
		if (out_sample > 1.0) {
			WriteDebug("Clip positive: %f\n", out_sample);
			out_sample = 1.0;
		}
		else if (out_sample < -1.0) {
			WriteDebug("Clip negative: %f\n", out_sample);
			out_sample = -1.0;
		}
		#endif
		if (large_sample) {
			out_sample = exp(out_sample*(1 + log(a)) - 1)/a; // a law
		}
		else { // small sample
			out_sample = out_sample*(1 + log(a))/a; // a law
		}
		if (sample_neg) {
			out_sample *= -1;
		}
		output->pushSample((TJBox_AudioSample)out_sample);
	}
}

void dsp_t::fp(circular_buffer_t *input, circular_buffer_t *output, int buf_size) {
	double mantissa_bits = quantize_depth_with_cv_value*10/16;
	double scale_bits = quantize_depth_with_cv_value*5/16;
	// 1/16 sign bit

	for (int i = 0; i < buf_size; i++) {
		TJBox_AudioSample in_sample = input->popSample();
		// store sign bit
		bool sample_neg = in_sample < 0;
		in_sample = fabs(in_sample);
		// convert to code
		double mantissa_max = pow(2, mantissa_bits);
		double mantissa = in_sample*mantissa_max;
		// remove the leading zeros
		int leading_zeros = 0;
		while (mantissa*2 < mantissa_max-1 && leading_zeros < pow(2, scale_bits)-1) {
			mantissa *= 2;
			leading_zeros++;
		}
		// normalize the mantissa
		mantissa /= mantissa_max;
		// quantize the mantissa
		TJBox_AudioSample mantissa_sample = (TJBox_AudioSample)mantissa;
		if (leading_zeros < pow(2, scale_bits)-1) {
			midtread(&mantissa_sample, mantissa_bits+1); // leading 1
		}
		else {
			midtread(&mantissa_sample, mantissa_bits); // leading 0
		}
		mantissa = mantissa_sample;
		// unnormalize
		mantissa *= mantissa_max;
		// replace the leading zeros
		while (leading_zeros) {
			mantissa /= 2;
			leading_zeros--;
		}
		// unconvert from code
		TJBox_AudioSample out_sample = (TJBox_AudioSample)(mantissa/mantissa_max);
		// replace sign bit
		if (sample_neg) {
			out_sample *= -1;
		}
		output->pushSample(out_sample);
	}
}

inline int max(int a, int b) {
	return a > b ? a : b;
}

void dsp_t::fftnx(circular_buffer_t *input, circular_buffer_t *output, int buf_size, int batch_mult) {
    //printf("Output Offset: %d, Buffer Size: %d\n", output->offset(), buf_size);
    kiss_fft_cfg fft_cfg = fft_cfg_1x;
    kiss_fft_cfg ifft_cfg = ifft_cfg_1x;
    if (batch_mult == 2) {
        fft_cfg = fft_cfg_2x;
        ifft_cfg = ifft_cfg_2x;
    }
    else if (batch_mult == 4) {
        fft_cfg = fft_cfg_4x;
        ifft_cfg = ifft_cfg_4x;
    }
	int stride = BATCH_SIZE;
    int stride_help = 0;
	if (properties->downsample_enable && properties->quantize_route == ROUTE_MID) {
        stride = (int)ceil(downsample_rate_with_cv_value*BATCH_SIZE/MAX_DOWNSAMPLE_RATE);
        while (1) {
            int output_offset_calc = output->offset() + stride*(int)(input->offset()/(stride+stride_help));
            if (output_offset_calc >= buf_size) {
                break;
            }
            //printf("Stride too big...\n");
            stride_help--;
        }
        while (input->offset() >= stride + stride_help) {
            int output_offset_calc = output->offset() + stride*(int)(input->offset()/(stride+stride_help));
            if (output_offset_calc <= buf_size+stride || buf_size <= 0) {
                break;
            }
            //printf("Stride too small...\n");
            stride_help++;
        }
	}
	while (input->offset() >= stride + stride_help) {
		int window_size = batch_mult*BATCH_SIZE;
		// !!! int size = (int)(log((double)window_size)/log(2.0));
		// Get a window full of samples
		input->moveTail(stride + stride_help);
		for (int i = 0; i < window_size; i++) {
			//quantization_window[i] = input->readSample(i-window_size);
            cpx_in[i].r = input->readSample(i-window_size);
            cpx_in[i].i = 0;
		}
		// !!! JBox_FFTRealForward(size, quantization_window);
        kiss_fft(fft_cfg, cpx_in, cpx_out);
		for (int i = 0; i < window_size; i++) {
			//quantization_window[i] /= window_size/2;
			//midtread(quantization_window+i, quantize_depth_with_cv_value);
			//quantization_window[i] *= window_size/2;
            // r
            cpx_out[i].r /= window_size/2;
            midtread(&(cpx_out[i].r), quantize_depth_with_cv_value);
            cpx_out[i].r *= window_size/2;
            // i
            cpx_out[i].i /= window_size/2;
            midtread(&(cpx_out[i].i), quantize_depth_with_cv_value);
            cpx_out[i].i *= window_size/2;
		}
		// !!! JBox_FFTRealInverse(size, quantization_window);
        kiss_fft(ifft_cfg, cpx_out, cpx_in);
		for (int i = window_size-stride; i < window_size; i++) {
			//output->pushSample(quantization_window[i]);
            output->pushSample(cpx_in[i].r/window_size);
		}
	}
	if (output->offset() < buf_size) {
		//printf("Preventing fftnx output overrun...\n");
		output->moveTail(output->offset() - buf_size);
	}
	else if (output->offset() > 4*buf_size && buf_size > 0) {
		//printf("Preventing fftnx delay...\n");
		output->popSample();
	}
	//WriteDebug("buf_size: %d, output offset: %d\n", buf_size, output->offset());
}

inline void scale(float *x, float *y, double u, double v) {
	double r, i;
	r = *x*u - *y*v;
	i = *x*v + *y*u;
	*x = (float)r;
	*y = (float)i;
}

#if COS_TABLE_SIZE
inline double dsp_t::tcos(double x) {
	double test = x;
	int num = 0;
	if (x > 2*PI) { 
		double v = x / (2*PI);
		int v_int = quickFloor(v);
		x -= v_int*(2*PI);
		num = 1;
	}
	else if (x < 0) {
		double v = x / (-2*PI);
		int v_int = quickFloor(v);
		x += (v_int+1)*(2*PI);
		num = 2;
	}
	double i_double = x*(COS_TABLE_SIZE-1)/(2*PI);
	int i_int = quickFloor(i_double);
	double eta = i_double - i_int;
	double result = cos_table[i_int+1]*eta + (1-eta)*cos_table[i_int]; //cos(i*2*PI/(COS_TABLE_SIZE-1));
	#if BLAM_DEBUG
	if (abs(cos(test)) - abs(result) > 0.0001) { 
		WriteDebug("Error: tcos inaccurate: %f, %f, %d\n", cos(test), result, num);
	}
	#endif
	return result;
}
#endif

void dsp_t::mdctnx(circular_buffer_t *input, circular_buffer_t *output, int buf_size, int batch_mult) {
	// Bosi - Intro to Digital Audio Coding and Standards
	int stride = BATCH_SIZE;
    int stride_help = 0;
	if (properties->downsample_enable && properties->quantize_route == ROUTE_MID) {
		stride = (int)ceil(downsample_rate_with_cv_value*BATCH_SIZE/MAX_DOWNSAMPLE_RATE);
        while (1) {
            int output_offset_calc = output->offset() + stride*(int)(input->offset()/(stride+stride_help));
            if (output_offset_calc >= buf_size) {
                break;
            }
            //printf("Stride too big...\n");
            stride_help--;
        }
        while (input->offset() >= stride + stride_help) {
            int output_offset_calc = output->offset() + stride*(int)(input->offset()/(stride+stride_help));
            if (output_offset_calc <= buf_size+stride || buf_size <= 0) {
                break;
            }
            //printf("Stride too small...\n");
            stride_help++;
        }
	}
	while (input->offset() >= stride + stride_help) {
		kiss_fft_cfg fft_cfg = fft_cfg_1x;
		kiss_fft_cfg ifft_cfg = ifft_cfg_1x;
		if (batch_mult == 2) {
			fft_cfg = fft_cfg_2x;
			ifft_cfg = ifft_cfg_2x;
		}
		else if (batch_mult == 4) {
			fft_cfg = fft_cfg_4x;
			ifft_cfg = ifft_cfg_4x;
		}
		int window_size = batch_mult*BATCH_SIZE;
		// Get a window full of samples
		input->moveTail(stride + stride_help);
		double n0 = (window_size/2 + 1)/2;
		// pre-twiddle
		for (int i = 0; i < window_size; i++) {
			cpx_in[i].r = input->readSample(i-window_size);
			cpx_in[i].i = 0;
			double theta = (-2*PI)*i/(2*window_size);
			scale(&cpx_in[i].r, &cpx_in[i].i, cos(theta), sin(theta));
			/*
			complex<double > in_sample(input->readSample(i-window_size), 0);
			double theta = -2*PI*i/(2*window_size);
			complex<double > pre_twiddle(cos(theta), sin(theta));
			in_sample *= pre_twiddle;
			cpx_in[i].r = in_sample.real();
			cpx_in[i].i = in_sample.imag();
			*/
		}
		kiss_fft(fft_cfg, cpx_in, cpx_out);
		// post-twiddle
		for (int i = 0; i < window_size; i++) {
			double theta = (-2*PI)*n0*(i + 0.5)/window_size;
			scale(&cpx_out[i].r, &cpx_out[i].i, cos(theta), sin(theta));
			/*
			complex<double> fft_sample(cpx_out[i].r, cpx_out[i].i);
			double theta = -2*PI*n0*(i + 0.5)/window_size;
			complex<double> post_twiddle(cos(theta), sin(theta));
			fft_sample *= post_twiddle;
			cpx_out[i].r = fft_sample.real();
			cpx_out[i].i = fft_sample.imag();
			*/
		}
		// quantize
		for (int i = 0; i < window_size; i++) {
			cpx_out[i].r /= window_size/2;
			cpx_out[i].i /= window_size/2;
			midtread(&cpx_out[i].r, 1.2*quantize_depth_with_cv_value);
			midtread(&cpx_out[i].i, 1.2*quantize_depth_with_cv_value);
			cpx_out[i].r *= window_size/2;
			cpx_out[i].i *= window_size/2;
		}
		// pre-twiddle
		for (int i = 0; i < window_size; i++) {
			double theta = (2*PI)*n0*i/window_size;
			scale(&cpx_out[i].r, &cpx_out[i].i, cos(theta), sin(theta));
			/*
			complex<double> fft_sample(cpx_out[i].r, cpx_out[i].i);
			double theta = 2*PI*n0*i/window_size;
			complex<double> pre_twiddle(cos(theta), sin(theta));
			fft_sample *= pre_twiddle;
			cpx_out[i].r = fft_sample.real();
			cpx_out[i].i = fft_sample.imag();
			*/
		}
		kiss_fft(ifft_cfg, cpx_out, cpx_in);
		// post-twiddle
		for (int i = window_size-stride; i < window_size; i++) {
			double theta = (2*PI)*(i + n0)/(2*window_size);
			scale(&cpx_in[i].r, &cpx_in[i].i, cos(theta), sin(theta));
			output->pushSample((TJBox_AudioSample)cpx_in[i].r/window_size);
			/*
			complex<double> out_sample(cpx_in[i].r, cpx_in[i].i);
			double theta = 2*PI*(i + n0)/(2*window_size);
			complex<double> post_twiddle(cos(theta), sin(theta));
			out_sample *= post_twiddle;
			output->pushSample((TJBox_AudioSample)out_sample.real()/window_size);
			*/
		}
	}
	if (output->offset() < buf_size) {
		//WriteDebug("Preventing mdctnx output overrun...\n");
		output->moveTail(output->offset() - buf_size);
	}
	else if (output->offset() > 4*buf_size && buf_size > 0) {
		//WriteDebug("Preventing mdctnx delay...\n");
		output->popSample();
	}
}

inline double abs(peak_t p) {
	return /*sqrt(*/p.r*p.r + p.i*p.i/*)*/; // Incorrect for speed !!!
}

void quickSort(peak_t arr[], int left, int right) {
	int i = left, j = right;
    peak_t tmp;
    double pivot = abs(arr[(left + right)/2]);
    // partition
    while (i <= j) {
		while (abs(arr[i]) < pivot) {
			i++;
		}
		while (abs(arr[j]) > pivot) {
			j--;
		}
        if (i <= j) {
			tmp = arr[i];
            arr[i] = arr[j];
            arr[j] = tmp;
            i++;
            j--;
        }
	};
    // recursion
	if (left < j) {
		quickSort(arr, left, j);
	}
    if (i < right) {
		quickSort(arr, i, right);
	}
}

void dsp_t::fft_peaks(circular_buffer_t *input, circular_buffer_t *output, int buf_size, int batch_mult) {
    kiss_fft_cfg fft_cfg = fft_cfg_1x;
    kiss_fft_cfg ifft_cfg = ifft_cfg_1x;
    if (batch_mult == 2) {
        fft_cfg = fft_cfg_2x;
        ifft_cfg = ifft_cfg_2x;
    }
    else if (batch_mult == 4) {
        fft_cfg = fft_cfg_4x;
        ifft_cfg = ifft_cfg_4x;
    }
	int stride = BATCH_SIZE;
    int stride_help = 0;
	if (properties->downsample_enable && properties->quantize_route == ROUTE_MID) {
		stride = (int)ceil(downsample_rate_with_cv_value*BATCH_SIZE/MAX_DOWNSAMPLE_RATE);
        while (1) {
            int output_offset_calc = output->offset() + stride*(int)(input->offset()/(stride+stride_help));
            if (output_offset_calc >= buf_size) {
                break;
            }
            //printf("Stride too big...\n");
            stride_help--;
        }
        while (input->offset() >= stride + stride_help) {
            int output_offset_calc = output->offset() + stride*(int)(input->offset()/(stride+stride_help));
            if (output_offset_calc <= buf_size+stride || buf_size <= 0) {
                break;
            }
            //printf("Stride too small...\n");
            stride_help++;
        }
	}
	while (input->offset() >= stride + stride_help) {
		int window_size = batch_mult*BATCH_SIZE;
		double knob = log(quantize_depth_with_cv_value/MIN_QUANTIZE_DEPTH)/(DEPTH_VALUE_CONSTANT*log(2.0));
		double num_peaks = 1 + (window_size-1)*knob;
		// !!! int size = (int)(log((double)window_size)/log(2.0));
		// Get a window full of samples
		input->moveTail(stride + stride_help);
		for (int i = 0; i < window_size; i++) {
			//quantization_window[i] = input->readSample(i-window_size);
			cpx_in[i].r = input->readSample(i-window_size);
			cpx_in[i].i = 0.0;
		}
		// fft
		kiss_fft(fft_cfg, cpx_in, cpx_out);
		// !!! JBox_FFTRealForward(size, quantization_window);
		for (int i = 0; i < window_size; i++) {
			peaks[i].bin = i;
			//peaks[i].r = quantization_window[i];
            //peaks[i].i = 0;
            peaks[i].r = cpx_out[i].r;
			peaks[i].i = cpx_out[i].i;
			//quantization_window[i] = 0;
            cpx_out[i].r = 0;
            cpx_out[i].i = 0;
		}
		quickSort(peaks, 0, window_size-1);
		for (int i = 0; i < num_peaks; i++) {
			int j = window_size-1-i;
			//quantization_window[peaks[j].bin] = (TJBox_AudioSample)peaks[j].r;
			//quantization_window[peaks[j].bin] /= window_size/2;
			//midtread(quantization_window+peaks[j].bin, 16);
			//quantization_window[peaks[j].bin] *= window_size/2;
            // r
            cpx_out[peaks[j].bin].r = (TJBox_AudioSample)peaks[j].r;
            cpx_out[peaks[j].bin].r /= window_size/2;
            midtread(&(cpx_out[peaks[j].bin].r), 16);
            cpx_out[peaks[j].bin].r *= window_size/2;
            // i
            cpx_out[peaks[j].bin].i = (TJBox_AudioSample)peaks[j].i;
            cpx_out[peaks[j].bin].i /= window_size/2;
            midtread(&(cpx_out[peaks[j].bin].i), 16);
            cpx_out[peaks[j].bin].i *= window_size/2;
		}
		// ifft
		// !!! JBox_FFTRealInverse(size, quantization_window);
		kiss_fft(ifft_cfg, cpx_out, cpx_in);
		for (int i = window_size-stride; i < window_size; i++) {
			output->pushSample(cpx_in[i].r/window_size);
			//output->pushSample(quantization_window[i]);
		}
	}
	if (output->offset() < buf_size) {
		//WriteDebug("Preventing fft_peaks output overrun...\n");
		output->moveTail(output->offset() - buf_size);
	}
	else if (output->offset() > 4*buf_size && buf_size > 0) {
		//WriteDebug("Preventing fft_peaks delay...\n");
		output->popSample();
	}
}

void dsp_t::mdct_peaks(circular_buffer_t *input, circular_buffer_t *output, int buf_size, int batch_mult) {
	int stride = BATCH_SIZE;
    int stride_help = 0;
	if (properties->downsample_enable && properties->quantize_route == ROUTE_MID) {
		stride = (int)ceil(downsample_rate_with_cv_value*BATCH_SIZE/MAX_DOWNSAMPLE_RATE);
        while (1) {
            int output_offset_calc = output->offset() + stride*(int)(input->offset()/(stride+stride_help));
            if (output_offset_calc >= buf_size) {
                break;
            }
            //printf("Stride too big...\n");
            stride_help--;
        }
        while (input->offset() >= stride + stride_help) {
            int output_offset_calc = output->offset() + stride*(int)(input->offset()/(stride+stride_help));
            if (output_offset_calc <= buf_size+stride || buf_size <= 0) {
                break;
            }
            //printf("Stride too small...\n");
            stride_help++;
        }
	}
	while (input->offset() >= stride + stride_help) {
		kiss_fft_cfg fft_cfg = fft_cfg_1x;
		kiss_fft_cfg ifft_cfg = ifft_cfg_1x;
		if (batch_mult == 2) {
			fft_cfg = fft_cfg_2x;
			ifft_cfg = ifft_cfg_2x;
		}
		else if (batch_mult == 4) {
			fft_cfg = fft_cfg_4x;
			ifft_cfg = ifft_cfg_4x;
		}
		int window_size = batch_mult*BATCH_SIZE;
		double knob = log(quantize_depth_with_cv_value/MIN_QUANTIZE_DEPTH)/(DEPTH_VALUE_CONSTANT*log(2.0));
		double num_peaks = 2 + (window_size-2)*knob;
		// Get a window full of samples
		input->moveTail(stride + stride_help);
		double n0 = (window_size/2 + 1)/2;
		// pre-twiddle
		for (int i = 0; i < window_size; i++) {
			cpx_in[i].r = input->readSample(i-window_size);
			cpx_in[i].i = 0;
			double theta = (-2*PI)*i/(2*window_size);
			scale(&cpx_in[i].r, &cpx_in[i].i, cos(theta), sin(theta));
			/*
			complex<double> in_sample(input->readSample(i-window_size), 0);
			double theta = -2*PI*i/(2*window_size);
			complex<double> pre_twiddle(cos(theta), sin(theta));
			in_sample *= pre_twiddle;
			cpx_in[i].r = in_sample.real();
			cpx_in[i].i = in_sample.imag();
			*/
		}
		kiss_fft(fft_cfg, cpx_in, cpx_out);
		// post-twiddle and load the peaks
		for (int i = 0; i < window_size; i++) {
			double theta = (-2*PI)*n0*(i + 0.5)/window_size;
			scale(&cpx_out[i].r, &cpx_out[i].i, cos(theta), sin(theta));
			peaks[i].bin = i;
			peaks[i].r = cpx_out[i].r;
			peaks[i].i = cpx_out[i].i;
			cpx_out[i].r = 0;
			cpx_out[i].i = 0;
			/*
			complex<double> fft_sample(cpx_out[i].r, cpx_out[i].i);
			double theta = -2*PI*n0*(i + 0.5)/window_size;
			complex<double> post_twiddle(cos(theta), sin(theta));
			fft_sample *= post_twiddle;
			peaks[i].bin = i;
			peaks[i].r = fft_sample.real();
			peaks[i].i = fft_sample.imag();
			cpx_out[i].r = 0;
			cpx_out[i].i = 0;
			*/
		}
		quickSort(peaks, 0, window_size-1);
		// copy the peaks and quantize
		for (int i = 0; i < num_peaks; i++) {
			int j = window_size-1-i;		
			cpx_out[peaks[j].bin].r = (float)peaks[j].r;
			cpx_out[peaks[j].bin].i = (float)peaks[j].i;
			cpx_out[peaks[j].bin].r /= window_size/2;
			cpx_out[peaks[j].bin].i /= window_size/2;
			midtread(&cpx_out[peaks[j].bin].r, 16);
			midtread(&cpx_out[peaks[j].bin].i, 16);
			cpx_out[peaks[j].bin].r *= window_size/2;
			cpx_out[peaks[j].bin].i *= window_size/2;
		}
		// pre-twiddle
		for (int i = 0; i < window_size; i++) {
			double theta = (2*PI)*n0*i/window_size;
			scale(&cpx_out[i].r, &cpx_out[i].i, cos(theta), sin(theta));
			/*
			complex<double> fft_sample(cpx_out[i].r, cpx_out[i].i);
			double theta = 2*PI*n0*i/window_size;
			complex<double> pre_twiddle(cos(theta), sin(theta));
			fft_sample *= pre_twiddle;
			cpx_out[i].r = fft_sample.real();
			cpx_out[i].i = fft_sample.imag();
			*/
		}
		kiss_fft(ifft_cfg, cpx_out, cpx_in);
		// post-twiddle
		for (int i = window_size-stride; i < window_size; i++) {
			double theta = (2*PI)*(i + n0)/(2*window_size);
			scale(&cpx_in[i].r, &cpx_in[i].i, cos(theta), sin(theta));
			output->pushSample((TJBox_AudioSample)cpx_in[i].r/window_size);
			/*
			complex<double> out_sample(cpx_in[i].r, cpx_in[i].i);
			double theta = 2*PI*(i + n0)/(2*window_size);
			complex<double> post_twiddle(cos(theta), sin(theta));
			out_sample *= post_twiddle;
			output->pushSample((TJBox_AudioSample)out_sample.real()/window_size);
			*/
		}
	}
	if (output->offset() < buf_size) {
		//WriteDebug("Preventing mdct_peaks output overrun...\n");
		output->moveTail(output->offset() - buf_size);
	}
	else if (output->offset() > 4*buf_size && buf_size > 0) {
		//WriteDebug("Preventing mdct_peaks delay...\n");
		output->popSample();
	}
}

void dsp_t::quantize(circular_buffer_t *input, circular_buffer_t *output, int buf_size) {
	// Time Uniform - midtread quantizer
	if (properties->quantize_algorithm == 0) {
		midtread(input, output, buf_size);
	}
	else if (properties->quantize_algorithm == 1) {
		midrise(input, output, buf_size);
	}
	else if (properties->quantize_algorithm == 2) {
		powlaw(input, output, buf_size);
	}
	else if (properties->quantize_algorithm == 3) {
		mulaw(input, output, buf_size);
	}
	else if (properties->quantize_algorithm == 4) {
		alaw(input, output, buf_size);
	}
	else if (properties->quantize_algorithm == 5) {
		fp(input, output, buf_size);
	}
	else if (properties->quantize_algorithm == 6) {
		// fft1x
		fftnx(input, output, buf_size, 1); 
	}
	else if (properties->quantize_algorithm == 7) {
		// fft4x
		fftnx(input, output, buf_size, 4);
	}
	else if (properties->quantize_algorithm == 8) {
		// mdct1x
		mdctnx(input, output, buf_size, 1);
	}
	else if (properties->quantize_algorithm == 9) {
		// mdct2x
		mdctnx(input, output, buf_size, 2);
	}
	else if (properties->quantize_algorithm == 10) {
		// fft starved
		fft_peaks(input, output, buf_size, 1);
	}
	else if (properties->quantize_algorithm == 11) {
		// mdct starved
		mdct_peaks(input, output, buf_size, 1);
	}
}

void dsp_t::leaky(circular_buffer_t *input, int buf_size, int channel) {
	const double tao = 0.01;
	double output = 0;
	for (int i = 0; i < buf_size; i++) {
		double a1 = -1.0*exp(-1.0/(tao*INTERNAL_SAMPLE_RATE));
		double b0 = 1 + a1;
		output = b0*fabs(input->readSample(i)) - a1*volume_prev[channel];
		volume_prev[channel] = output;
	}
	volume[channel] = 12*log10(output+1);
	if (volume[channel] > 1.0) {
		volume[channel] = 1.0;
	}
}

void dsp_t::clear_peaks_list(void) {
	lowest_peak = peaks_list;
	for (int i = 0; i < NUM_PITCH_PEAKS; i++) {
		peaks_list[i].bin = 0;
		peaks_list[i].r = 0;
		if (i > 0) {
			peaks_list[i-1].next = peaks_list+i;
		}
		peaks_list[i].next = NULL;
	}
}

inline double magnitude(kiss_fft_cpx sample) {
	return sqrt(sample.r*sample.r + sample.i*sample.i);
}

inline double abs(kiss_fft_cpx sample) {
	return /*sqrt(*/sample.r*sample.r + sample.i*sample.i/*)*/; // Incorrect for speed !!!
}

void dsp_t::fundamental(circular_buffer_t *input, int buf_size, int channel) {
	kiss_fft_cfg fft_cfg = fft_cfg_8x;
	//kiss_fft_cfg ifft_cfg = ifft_cfg_8x;
	// copy data to the pitchSamples
	for (int i = 0; i < buf_size; i++) {
		pitchSamples[channel]->pushSample(input->readSample(i));
	}
	if (pitchSamples[channel]->offset() < BATCH_SIZE) {
		return;
	}
	while (pitchSamples[channel]->offset() >= BATCH_SIZE) {
		int window_size = 8*BATCH_SIZE;
		//if (pitchSamples[channel]->offset() != window_size) {
		//	return pitch_prev[channel];
		//}
		//pitchSamples[channel]->moveTail(window_size);
		pitchSamples[channel]->moveTail(BATCH_SIZE);
		//int size = (int)(log((double)window_size)/log(2.0));
		// Get a window full of samples
		for (int i = 0; i < window_size; i++) {
			//quantization_window[i] = pitchSamples[channel]->readSample(i-window_size);
			cpx_in[i].r = pitchSamples[channel]->readSample(i-window_size);
			cpx_in[i].i = 0;
		}
		// fft
		//JBox_FFTRealForward(size, quantization_window);
		kiss_fft(fft_cfg, cpx_in, cpx_out);
		// find the peaks
		clear_peaks_list();
		// find the peaks
		for (int i = 0; i < window_size; i++) {
			peak_node_t *after_peak = lowest_peak;
			peak_node_t *before_peak = lowest_peak;
			int peak_count = 0;
			//double sample = fabs(quantization_window[i]);
			double sample = abs(cpx_out[i]); 
			while ((peak_count < NUM_PITCH_PEAKS) && (sample > after_peak->r)) {  // ??? relies on short circuit
				peak_count++;
				before_peak = after_peak;
				after_peak = after_peak->next;
			}
			if (after_peak != lowest_peak) {
				if (before_peak == lowest_peak) {
					// overwrite the lowest peak
					lowest_peak->bin = i;
					lowest_peak->r = sample;
				}
				else {
					// lowest peak is removed, inserted as new peak
					peak_node_t *new_peak = lowest_peak;
					lowest_peak = lowest_peak->next;
					new_peak->next = after_peak;
					before_peak->next = new_peak;
					new_peak->bin = i;
					new_peak->r = sample;
				}
			}

		}
		peak_node_t *peak = lowest_peak;
		int bin = -1;
		// get the highest peak's bin
		for (int i = 0; i < NUM_PITCH_PEAKS; i++) {
			//WriteDebug("%d:%f ", peak->bin, peak->r);
			if (bin == -1 || peak->bin < bin) {
				bin = peak->bin;
			}
			peak = peak->next;
		}
		//WriteDebug("\n");
		// Quadratic Interpolation of Spectral Peaks
		// ccrma.stanford.edu/~jos/sasp/Quadratic_Interpolation_Spectral_Peaks.html 
		double alpha = 0;
		if (bin > 0) {
			alpha = magnitude(cpx_out[bin-1]); //fabs(quantization_window[bin-1]);
		}
		double beta = magnitude(cpx_out[bin]); //fabs(quantization_window[bin]);
		double gamma = 0;
		if (bin+1 < window_size) {
			gamma = magnitude(cpx_out[bin+1]); //fabs(quantization_window[bin+1]);
		}
		double p = 0.5*(alpha-gamma)/(alpha-2*beta+gamma);
		//WriteDebug("bin+p:%f ", bin+p);
		/*
		// find the lowest bin
		peak = lowest_peak;
		for (int i = 0; i < NUM_PITCH_PEAKS; i++) {
			WriteDebug("%d:%f ", peak->bin, peak->r); 
			if (peak->bin > 0 && peak->bin < bin) {
				bin = peak->bin;
			}
			peak = peak->next;
		}
		WriteDebug("\n");
		*/
		double freq = (bin+p)*INTERNAL_SAMPLE_RATE/window_size;
		double octave = log(freq)/log(2.0);
		octave -= 2;
		if (octave >= 0) {
		}
		else {
			octave = 0;
			//WriteDebug("Forcing octave to 0 at freq: %f\n", freq);
		}
		pitch[channel] = octave/10;
		if (pitch[channel] > 1) {
			pitch[channel] = 1;
		}
		//WriteDebug("Freq: %f Octave: %f, Pitch: %f\n", freq, octave, pitch);
		pitch_prev[channel] = pitch[channel]; // unused
	}
}

void dsp_t::apply_envelopes(void) {
	// Calculate Envelopes
	double active_volume = 0;
	double active_pitch = 0;
	// Volume Envelope Calculation
	if (properties->downsample_env_follow > 0 || properties->quantize_env_follow > 0 || properties->volume_env_cv_connected) {
		if (active[left_channel] && active[right_channel]) {
			active_volume = volume[left_channel];
			active_volume += volume[right_channel];
			active_volume /= 2;
		}
		else if (active[left_channel]) {
			active_volume = volume[left_channel];
		}
		else if (active[right_channel]) {
			active_volume = volume[right_channel];
		}
		volEnable = true;
	}
	else {
		volEnable = false;
	}
	// Pitch Envelope Calculation
	if (properties->downsample_pitch_follow > 0 || properties->quantize_pitch_follow > 0 || properties->pitch_env_cv_connected) {
		if (active[left_channel] && active[right_channel]) {
			active_pitch = pitch[left_channel];
			active_pitch += pitch[right_channel];
			active_pitch /= 2;
			//WriteDebug("%f\n", active_pitch);
		}
		else if (active[left_channel]) {
			active_pitch = pitch[left_channel];
		}
		else if (active[right_channel]) {
			active_pitch = pitch[right_channel];
		}
		pitchEnable = true;
	}
	else {
		pitchEnable = false;
	}
	// Write CV Out
	if (properties->volume_env_cv_connected) {
		outputs->volume_env_cv = active_volume;
	}
	if (properties->pitch_env_cv_connected) {
		outputs->pitch_env_cv = active_pitch;
	}

	double downsample_rate_with_cv_filtered = properties->downsample_rate_with_cv_filtered;
	double quantize_depth_with_cv_filtered = properties->quantize_depth_with_cv_filtered;

	// apply volume enveope to rate
	if (properties->downsample_env_inv) {
		downsample_rate_with_cv_filtered -= ((double)properties->downsample_env_follow/255)*active_volume*downsample_rate_with_cv_filtered;
	}
	else {
		downsample_rate_with_cv_filtered += ((double)properties->downsample_env_follow/255)*active_volume*(1 - downsample_rate_with_cv_filtered);
	}
	// apply pitch envelope to rate
	if (properties->downsample_pitch_inv) {
		downsample_rate_with_cv_filtered -= ((double)properties->downsample_pitch_follow/255)*active_pitch*downsample_rate_with_cv_filtered;
	}
	else {
		downsample_rate_with_cv_filtered += ((double)properties->downsample_pitch_follow/255)*active_pitch*(1 - downsample_rate_with_cv_filtered);
	}

	// apply volume enveope to depth
	if (properties->quantize_env_inv) {
		quantize_depth_with_cv_filtered -= ((double)properties->quantize_env_follow/255)*active_volume*quantize_depth_with_cv_filtered;
	}
	else {
		quantize_depth_with_cv_filtered += ((double)properties->quantize_env_follow/255)*active_volume*(1 - quantize_depth_with_cv_filtered);
	}
	// apply pitch envelope to depth
	if (properties->quantize_pitch_inv) {
		quantize_depth_with_cv_filtered -= ((double)properties->quantize_pitch_follow/255)*active_pitch*quantize_depth_with_cv_filtered;
	}
	else {
		quantize_depth_with_cv_filtered += ((double)properties->quantize_pitch_follow/255)*active_pitch*(1 - quantize_depth_with_cv_filtered);
	}

	downsample_rate_with_cv_value = (pow(2, downsample_rate_with_cv_filtered*8.7846348455575205777914165223737)*100);
    quantize_depth_with_cv_value = (pow(2, quantize_depth_with_cv_filtered*2.6780719051126376521296805705106)*2.5);
}

// dsp_t
dsp_t::dsp_t(data_t const *const properties_init, outputs_t *const outputs_init) : 
	properties(properties_init), outputs(outputs_init),
	downsample_rate_with_cv_value(0.0), quantize_depth_with_cv_value(0.0) {
	for (int i = 0; i < number_of_channels; i++) {
		rawInSamples[i] = new circular_buffer_t;
		systemInSamples[i] = new circular_buffer_t;
		downSamples[i] = new circular_buffer_t;
		upSamples[i] = new circular_buffer_t;
		rawOutSamples[i] = new circular_buffer_t;
		quantSamples[i] = new circular_buffer_t;
		pitchSamples[i] = new circular_buffer_t;
		for (int j = 0; j < number_of_types; j++) {
			index_double[i][j] = 0;
		}
		volume[i] = 0;
		volume_prev[i] = 0;
		pitch[i] = 0;
		pitch_prev[i] = 0;
		lowpass[i] = new lowpass_t;
	}
	for (int i = 0; i < NUMBER_OF_CCRMA_SETTINGS; i++) {
		int number_of_zero_crossings = i+1;
		int h_size = SAMPLES_PER_ZERO_CROSSING*number_of_zero_crossings;
		h[i] = new double[h_size];
		create_window(h[i], number_of_zero_crossings);
	}
	//int alignment = JBox_GetMemoryAlignment();
	quantization_window = (TJBox_AudioSample *)malloc(sizeof(TJBox_AudioSample)*QUANTIZATION_WINDOW_SIZE);
    fft_cfg_1x = kiss_fft_alloc(BATCH_SIZE, false, 0, 0);
	ifft_cfg_1x = kiss_fft_alloc(BATCH_SIZE, true, 0, 0);
	fft_cfg_2x = kiss_fft_alloc(2*BATCH_SIZE, false, 0, 0);
	ifft_cfg_2x = kiss_fft_alloc(2*BATCH_SIZE, true, 0, 0);
	fft_cfg_4x = kiss_fft_alloc(4*BATCH_SIZE, false, 0, 0);
	ifft_cfg_4x = kiss_fft_alloc(4*BATCH_SIZE, true, 0, 0);
	fft_cfg_8x = kiss_fft_alloc(8*BATCH_SIZE, false, 0, 0);
	ifft_cfg_8x = kiss_fft_alloc(8*BATCH_SIZE, true, 0, 0);
	cpx_in = new kiss_fft_cpx[KISS_FFT_CPX_SIZE];
    cpx_out = new kiss_fft_cpx[KISS_FFT_CPX_SIZE];
	create_cos_table();
	lowest_peak = NULL;
	output_silent[left_channel] = true;
	output_silent[right_channel] = true;
	volEnable = false;
	pitchEnable = false;
}

dsp_t::~dsp_t() {
	for (int i = 0; i < number_of_channels; i++) {
		delete rawInSamples[i];
		delete systemInSamples[i];
		delete downSamples[i];
		delete upSamples[i];
		delete rawOutSamples[i];
		delete quantSamples[i];
		delete pitchSamples[i];
		delete lowpass[i];
	}
	for (int i = 0; i < NUMBER_OF_CCRMA_SETTINGS; i++) {
		delete[] h[i];
	}
	free(quantization_window);
	kiss_fft_free(fft_cfg_1x);
	kiss_fft_free(ifft_cfg_1x);
	kiss_fft_free(fft_cfg_2x);
	kiss_fft_free(ifft_cfg_2x);
	kiss_fft_free(fft_cfg_4x);
	kiss_fft_free(ifft_cfg_4x);
	kiss_fft_free(fft_cfg_8x);
	kiss_fft_free(ifft_cfg_8x);
	delete[] cpx_in;
    delete[] cpx_out;
}

void dsp_t::transport(double play_position) {
}	

void dsp_t::init(dsp_t const *const prev) {
	for (int i = 0; i < number_of_channels; i++) {
		rawInSamples[i]->clear();
		systemInSamples[i]->clear();
		downSamples[i]->clear();
		upSamples[i]->clear();
		rawOutSamples[i]->clear();
		quantSamples[i]->clear();
		pitchSamples[i]->clear();
		for (int j = 0; j < number_of_types; j++) {
			index_double[i][j] = 0;
		}
		volume[i] = 0;
		volume_prev[i] = 0;
		pitch[i] = 0;
		pitch_prev[i] = 0;
		lowpass[i]->reset();
	}
}

void dsp_t::process(TJBox_AudioSample **input_buffers, TJBox_AudioSample **output_buffers, int batch_size) {
	((data_t*)properties)->tick(1);
	bool connected[2];
	connected[left_channel] = properties->audio_in_left_connected && properties->audio_out_left_connected;
	connected[right_channel] = properties->audio_in_right_connected && properties->audio_out_right_connected;
	apply_envelopes();
	for (int channel = 0; channel < number_of_channels; channel++) {
		//double volume = 0;
		// copy data to the inSamples
		for (int i = 0; i < batch_size; i++) {
			rawInSamples[channel]->pushSample(input_buffers[channel][i]);
		}
		// silence detection
		bool input_silent = true;
		for (int i = 0; i < batch_size; i++) {
			if (input_buffers[channel][i] > kJBox_SilentThreshold || -input_buffers[channel][i] > kJBox_SilentThreshold) {
				input_silent = false;
				break;
			}
		}
		bool silent = input_silent && output_silent[channel];
		active[channel] = !silent && connected[channel];
		circular_buffer_t **outSamples = rawInSamples;
		//int out_size = batch_size;
		if (properties->onoffbypass == ONOFFBYPASS_ON && active[channel]) { // On
			// convert to 48000
			circular_buffer_t **curSamples = rawInSamples;
			double rho = (double)INTERNAL_SAMPLE_RATE/properties->system_sample_rate;
			int system_in_size;
			if (rho == 1) { // no resampling
				system_in_size = batch_size;
			}
			else if (rho > 1) { // going up
				system_in_size = pirp(curSamples[channel], systemInSamples[channel], batch_size, 16*BATCH_SIZE, 2, rho, up, false, &index_double[channel][in]);
				curSamples = systemInSamples;
			}
			else { // going down
				system_in_size = pirp(curSamples[channel], systemInSamples[channel], batch_size, 16*BATCH_SIZE, 2, rho, down, false, &index_double[channel][in]);
				curSamples = systemInSamples;
			}
			if (volEnable) {
				leaky(curSamples[channel], system_in_size, channel);
			}
			if (pitchEnable) {
				fundamental(curSamples[channel], system_in_size, channel);
			}
			if (properties->quantize_enable && properties->quantize_route == ROUTE_PRE) { // pre
				circular_buffer_t **preSamples = curSamples;
				quantize(preSamples[channel], quantSamples[channel], system_in_size);
				curSamples = quantSamples;
			}
			int down_size = system_in_size;
			rho = downsample_rate_with_cv_value/INTERNAL_SAMPLE_RATE;
			if (properties->downsample_enable) {
				circular_buffer_t **preSamples = curSamples;
				int order = properties->downsample_algorithm;
				// downsample
				if (order < NUMBER_OF_PIRP_SETTINGS) { // polynomial
					lowpass[channel]->tick(INTERNAL_SAMPLE_RATE, preSamples[channel], order, 1.5*downsample_rate_with_cv_value/2);
					down_size = pirp(preSamples[channel], downSamples[channel], system_in_size, system_in_size, order, rho, down, false, &index_double[channel][down]);
				}
				else { // ccrma
					down_size = ccrma(downsample_rate_with_cv_value, preSamples[channel], downSamples[channel], system_in_size, system_in_size, order+1-NUMBER_OF_PIRP_SETTINGS, rho, down, false, &index_double[channel][down]);
				}
				#if BLAM_DEBUG
				if (preSamples[channel]->offset() > 2*BATCH_SIZE) {
					WriteDebug("Error: preSamples is overflowing: %d\n", preSamples[channel]->offset());
				}
				#endif
				curSamples = downSamples;
			}
			if (properties->quantize_enable && properties->quantize_route == ROUTE_MID) { // mid
				circular_buffer_t **midSamples = curSamples;
				quantize(midSamples[channel], quantSamples[channel], down_size);
				curSamples = quantSamples;
			}
			int up_size = system_in_size;
			if (properties->downsample_enable) {
				circular_buffer_t **midSamples = curSamples;
				int order = properties->upsample_algorithm;
				// upsample
				if (order < NUMBER_OF_PIRP_SETTINGS) { // polynomial
					up_size = pirp(midSamples[channel], upSamples[channel], down_size, system_in_size, order, 1/rho, up, true, &index_double[channel][up]);
				}
				else { // ccrma
					up_size = ccrma(INTERNAL_SAMPLE_RATE, midSamples[channel], upSamples[channel], down_size, system_in_size, order+1-NUMBER_OF_PIRP_SETTINGS, 1/rho, up, true, &index_double[channel][up]);
				}
				#if BLAM_DEBUG
				if (midSamples[channel]->offset() > 2*BATCH_SIZE) {
					WriteDebug("Error: midSamples is overflowing: %d\n", midSamples[channel]->offset());
				}
				#endif
				curSamples = upSamples;
			}
			if (properties->quantize_enable && properties->quantize_route == ROUTE_POST) { // post
				circular_buffer_t **postSamples = curSamples;
				quantize(postSamples[channel], quantSamples[channel], up_size);
				curSamples = quantSamples;
			}
			rho = (double)properties->system_sample_rate/INTERNAL_SAMPLE_RATE;
			int system_out_size;
			if (rho == 1) { // no resampling
				system_out_size = up_size;
			}
			else if (rho > 1) { // going up
				system_out_size = pirp(curSamples[channel], rawOutSamples[channel], up_size, batch_size, 2, rho, up, true, &index_double[channel][out]);
				curSamples = rawOutSamples;
			}
			else { // going down
				system_out_size = pirp(curSamples[channel], rawOutSamples[channel], up_size, batch_size, 2, rho, down, true, &index_double[channel][out]);
				curSamples = rawOutSamples;
			}
			#if BLAM_DEBUG
			if (system_out_size != batch_size) {
				WriteDebug("Error: system_out_size: %d, %d\n", system_out_size, batch_size);
			}
			#endif
			outSamples = curSamples;
		}
		// copy data to the buffer
		output_silent[channel] = true;
		for (int i = 0; i < batch_size; i++) {
			if (outSamples[channel]->isEmpty()) {
				//WriteDebug("Error: outSamples is empty\n");
				break;
			}
			output_buffers[channel][i] = (TJBox_AudioSample)(properties->dry_wet_with_cv_filtered*outSamples[channel]->popSample() + (1 - properties->dry_wet_with_cv_filtered)*input_buffers[channel][i]); // dry/wet
			if (properties->onoffbypass == ONOFFBYPASS_OFF || !active[channel]) { // Off
				output_buffers[channel][i] = 0;
			}
			if (output_buffers[channel][i] > kJBox_SilentThreshold || -output_buffers[channel][i] > kJBox_SilentThreshold) {
				if (!properties->quantize_enable || properties->quantize_algorithm != 1) { // Ignore Midrise which will never be silent
					output_silent[channel] = false;
				}
			}
			// Safety Check
			if (output_buffers[channel][i] != output_buffers[channel][i]) {
				output_buffers[channel][i] = 0;
			}
			else if (output_buffers[channel][i] > 5.0) {
				output_buffers[channel][i] = 5.0;
			}
			else if (output_buffers[channel][i] < -5.0) {
				output_buffers[channel][i] = -5.0;
			}
		}
		while (!outSamples[channel]->isEmpty()) {
			//WriteDebug("Error: outSamples not empty\n");
			outSamples[channel]->popSample();
		}
	}
	if (active[left_channel] && !properties->audio_in_right_connected && properties->audio_out_right_connected) {
		for (int i = 0; i < batch_size; i++) {
			output_buffers[right_channel][i] = output_buffers[left_channel][i];
		}
	}
	if (active[right_channel] && !properties->audio_in_left_connected && properties->audio_out_left_connected) {
		for (int i = 0; i < batch_size; i++) {
			output_buffers[left_channel][i] = output_buffers[right_channel][i];
		}
	}
}
