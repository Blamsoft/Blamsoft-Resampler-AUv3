// Resampler Properties
// Copyright 2013 Blamsoft, Inc.
#define AUDIO_IN_LEFT 0
#define AUDIO_IN_RIGHT 1
#define AUDIO_OUT_LEFT 0
#define AUDIO_OUT_RIGHT 1
#define ONOFFBYPASS_MIN 0
#define ONOFFBYPASS_MAX 2
#define ONOFFBYPASS_OFF 0
#define ONOFFBYPASS_ON 1
#define ONOFFBYPASS_BYPASS 2
#define DOWNSAMPLE_ENABLE_MIN 0
#define DOWNSAMPLE_ENABLE_MAX 1
#define DOWNSAMPLE_ENABLE_OFF 0
#define DOWNSAMPLE_ENABLE_ON 1
#define DOWNSAMPLE_ALGORITHM_MIN 0
#define DOWNSAMPLE_ALGORITHM_MAX 11
#define DOWNSAMPLE_ALGORITHM_CLASSICMINUS1 0
#define DOWNSAMPLE_ALGORITHM_CLASSICMINUS2 1
#define DOWNSAMPLE_ALGORITHM_CLASSICMINUS3 2
#define DOWNSAMPLE_ALGORITHM_CLASSICMINUS4 3
#define DOWNSAMPLE_ALGORITHM_CLASSICMINUS5 4
#define DOWNSAMPLE_ALGORITHM_CLASSICMINUS6 5
#define DOWNSAMPLE_ALGORITHM_MODERNMINUS1 6
#define DOWNSAMPLE_ALGORITHM_MODERNMINUS2 7
#define DOWNSAMPLE_ALGORITHM_MODERNMINUS3 8
#define DOWNSAMPLE_ALGORITHM_MODERNMINUS4 9
#define DOWNSAMPLE_ALGORITHM_MODERNMINUS5 10
#define DOWNSAMPLE_ALGORITHM_MODERNMINUS6 11
#define DOWNSAMPLE_ENV_FOLLOW_MAX 255
#define DOWNSAMPLE_PITCH_FOLLOW_MAX 255
#define QUANTIZE_ENABLE_MIN 0
#define QUANTIZE_ENABLE_MAX 1
#define QUANTIZE_ENABLE_OFF 0
#define QUANTIZE_ENABLE_ON 1
#define QUANTIZE_ALGORITHM_MIN 0
#define QUANTIZE_ALGORITHM_MAX 11
#define QUANTIZE_ALGORITHM_SCRUNCHMINUS1 0
#define QUANTIZE_ALGORITHM_SCRUNCHMINUS2 1
#define QUANTIZE_ALGORITHM_SCRUNCHMINUS3 2
#define QUANTIZE_ALGORITHM_SCRUNCHMINUS4 3
#define QUANTIZE_ALGORITHM_SCRUNCHMINUS5 4
#define QUANTIZE_ALGORITHM_SCRUNCHMINUS6 5
#define QUANTIZE_ALGORITHM_SCATTERMINUS1 6
#define QUANTIZE_ALGORITHM_SCATTERMINUS2 7
#define QUANTIZE_ALGORITHM_SCATTERMINUS3 8
#define QUANTIZE_ALGORITHM_SCATTERMINUS4 9
#define QUANTIZE_ALGORITHM_SCATTERMINUS5 10
#define QUANTIZE_ALGORITHM_SCATTERMINUS6 11
#define QUANTIZE_ROUTE_MIN 0
#define QUANTIZE_ROUTE_MAX 2
#define QUANTIZE_ROUTE_PRE 0
#define QUANTIZE_ROUTE_MID 1
#define QUANTIZE_ROUTE_POST 2
#define QUANTIZE_ENV_FOLLOW_MAX 255
#define QUANTIZE_PITCH_FOLLOW_MAX 255
#define UPSAMPLE_ALGORITHM_MIN 0
#define UPSAMPLE_ALGORITHM_MAX 11
#define UPSAMPLE_ALGORITHM_CLASSICMINUS1 0
#define UPSAMPLE_ALGORITHM_CLASSICMINUS2 1
#define UPSAMPLE_ALGORITHM_CLASSICMINUS3 2
#define UPSAMPLE_ALGORITHM_CLASSICMINUS4 3
#define UPSAMPLE_ALGORITHM_CLASSICMINUS5 4
#define UPSAMPLE_ALGORITHM_CLASSICMINUS6 5
#define UPSAMPLE_ALGORITHM_MODERNMINUS1 6
#define UPSAMPLE_ALGORITHM_MODERNMINUS2 7
#define UPSAMPLE_ALGORITHM_MODERNMINUS3 8
#define UPSAMPLE_ALGORITHM_MODERNMINUS4 9
#define UPSAMPLE_ALGORITHM_MODERNMINUS5 10
#define UPSAMPLE_ALGORITHM_MODERNMINUS6 11

class data_t {
private:
    int counter;
public:
    // environment
    int master_tune;
    double master_tune_value;
    int system_sample_rate;
    // transport
    double tempo;
    // custom_properties
    int onoffbypass;
    int downsample_enable;
    int downsample_algorithm;
    bool downsample_env_inv;
    bool downsample_pitch_inv;
    int downsample_env_follow;
    int downsample_pitch_follow;
    double downsample_rate;
    int quantize_enable;
    int quantize_algorithm;
    int quantize_route;
    bool quantize_env_inv;
    bool quantize_pitch_inv;
    int quantize_env_follow;
    int quantize_pitch_follow;
    double quantize_depth;
    int upsample_algorithm;
    double dry_wet;
    // connections
    bool audio_in_left_connected;
    bool audio_in_right_connected;
    bool audio_out_left_connected;
    bool audio_out_right_connected;
    bool dry_wet_cv_connected;
    bool depth_cv_connected;
    bool rate_cv_connected;
    bool pitch_env_cv_connected;
    bool volume_env_cv_connected;
    // cv in values
    double dry_wet_cv_value;
    double depth_cv_value;
    double rate_cv_value;
    // processed values
    int downsample_env_follow_value;
    int downsample_pitch_follow_value;
    double downsample_rate_with_cv_filtered;
    double downsample_rate_with_cv_value;
    double downsample_rate_with_cv_filtered_prev;
    int quantize_env_follow_value;
    int quantize_pitch_follow_value;
    double quantize_depth_with_cv_filtered;
    double quantize_depth_with_cv_value;
    double quantize_depth_with_cv_filtered_prev;
    double dry_wet_with_cv_filtered;
    double dry_wet_with_cv;
    double quantize_depth_with_cv;
    double downsample_rate_with_cv;
    // constructor
    data_t(void) :
        counter(0),
        // environment
        master_tune(0),
        master_tune_value(0.0),
        system_sample_rate(44100),
        // transport
        tempo(128.0),
        // custom_properties
        onoffbypass(0),
        downsample_enable(0),
        downsample_algorithm(0),
        downsample_env_inv(false),
        downsample_pitch_inv(false),
        downsample_env_follow(0),
        downsample_pitch_follow(0),
        downsample_rate(0.0),
        quantize_enable(0),
        quantize_algorithm(0),
        quantize_route(0),
        quantize_env_inv(false),
        quantize_pitch_inv(false),
        quantize_env_follow(0),
        quantize_pitch_follow(0),
        quantize_depth(0.0),
        upsample_algorithm(0),
        dry_wet(0.0),
        // connections
        audio_in_left_connected(false),
        audio_in_right_connected(false),
        audio_out_left_connected(false),
        audio_out_right_connected(false),
        dry_wet_cv_connected(false),
        depth_cv_connected(false),
        rate_cv_connected(false),
        pitch_env_cv_connected(false),
        volume_env_cv_connected(false),
        // cv in values
        dry_wet_cv_value(0.0),
        depth_cv_value(0.0),
        rate_cv_value(0.0),
        // processed values
        downsample_env_follow_value(0),
        downsample_pitch_follow_value(0),
        downsample_rate_with_cv_filtered(0.0),
        downsample_rate_with_cv_value(0.0),
        downsample_rate_with_cv_filtered_prev(-1.0),
        quantize_env_follow_value(0),
        quantize_pitch_follow_value(0),
        quantize_depth_with_cv_filtered(0.0),
        quantize_depth_with_cv_value(0.0),
        quantize_depth_with_cv_filtered_prev(-1.0),
        dry_wet_with_cv_filtered(0.0),
        dry_wet_with_cv(0.0),
        quantize_depth_with_cv(0.0),
        downsample_rate_with_cv(0.0)
    {}
    // copy
    void copy(data_t *newData) {
        master_tune = newData->master_tune;
        master_tune_value = newData->master_tune_value;
        system_sample_rate = newData->system_sample_rate;
        tempo = newData->tempo;
        onoffbypass = newData->onoffbypass;
        downsample_enable = newData->downsample_enable;
        downsample_algorithm = newData->downsample_algorithm;
        downsample_env_inv = newData->downsample_env_inv;
        downsample_pitch_inv = newData->downsample_pitch_inv;
        downsample_env_follow = newData->downsample_env_follow;
        downsample_pitch_follow = newData->downsample_pitch_follow;
        downsample_rate = newData->downsample_rate;
        quantize_enable = newData->quantize_enable;
        quantize_algorithm = newData->quantize_algorithm;
        quantize_route = newData->quantize_route;
        quantize_env_inv = newData->quantize_env_inv;
        quantize_pitch_inv = newData->quantize_pitch_inv;
        quantize_env_follow = newData->quantize_env_follow;
        quantize_pitch_follow = newData->quantize_pitch_follow;
        quantize_depth = newData->quantize_depth;
        upsample_algorithm = newData->upsample_algorithm;
        dry_wet = newData->dry_wet;
        audio_in_left_connected = newData->audio_in_left_connected;
        audio_in_right_connected = newData->audio_in_right_connected;
        audio_out_left_connected = newData->audio_out_left_connected;
        audio_out_right_connected = newData->audio_out_right_connected;
        dry_wet_cv_connected = newData->dry_wet_cv_connected;
        depth_cv_connected = newData->depth_cv_connected;
        rate_cv_connected = newData->rate_cv_connected;
        pitch_env_cv_connected = newData->pitch_env_cv_connected;
        volume_env_cv_connected = newData->volume_env_cv_connected;
        dry_wet_cv_value = newData->dry_wet_cv_value;
        depth_cv_value = newData->depth_cv_value;
        rate_cv_value = newData->rate_cv_value;
        downsample_env_follow_value = newData->downsample_env_follow_value;
        downsample_pitch_follow_value = newData->downsample_pitch_follow_value;
        downsample_rate_with_cv_filtered = newData->downsample_rate_with_cv_filtered;
        downsample_rate_with_cv_value = newData->downsample_rate_with_cv_value;
        downsample_rate_with_cv_filtered_prev = newData->downsample_rate_with_cv_filtered_prev;
        quantize_env_follow_value = newData->quantize_env_follow_value;
        quantize_pitch_follow_value = newData->quantize_pitch_follow_value;
        quantize_depth_with_cv_filtered = newData->quantize_depth_with_cv_filtered;
        quantize_depth_with_cv_value = newData->quantize_depth_with_cv_value;
        quantize_depth_with_cv_filtered_prev = newData->quantize_depth_with_cv_filtered_prev;
        dry_wet_with_cv_filtered = newData->dry_wet_with_cv_filtered;
        dry_wet_with_cv = newData->dry_wet_with_cv;
        quantize_depth_with_cv = newData->quantize_depth_with_cv;
        downsample_rate_with_cv = newData->downsample_rate_with_cv;
    }
    // tick
    void tick(int divider) {
        if (counter == 0) {
            counter = divider;
            counter--;
        }
        else {
            counter--;
            return;
        }
        // Calculate filtered properties and ranged values
        downsample_rate_with_cv_filtered = (double)((0.2*(double)system_sample_rate/44100.0)*downsample_rate_with_cv + (1.0 - 0.2*(double)system_sample_rate/44100.0)*downsample_rate_with_cv_filtered);
        quantize_depth_with_cv_filtered = (double)((0.2*(double)system_sample_rate/44100.0)*quantize_depth_with_cv + (1.0 - 0.2*(double)system_sample_rate/44100.0)*quantize_depth_with_cv_filtered);
        dry_wet_with_cv_filtered = (double)((0.2*(double)system_sample_rate/44100.0)*dry_wet_with_cv + (1.0 - 0.2*(double)system_sample_rate/44100.0)*dry_wet_with_cv_filtered);
        if (downsample_rate_with_cv_filtered != downsample_rate_with_cv_filtered_prev) {
            downsample_rate_with_cv_value = (double)(pow(2, downsample_rate*(double)8.7846348455575205777914165223737)*100);
            downsample_rate_with_cv_filtered_prev = downsample_rate_with_cv_filtered;
        }
        if (quantize_depth_with_cv_filtered != quantize_depth_with_cv_filtered_prev) {
            quantize_depth_with_cv_value = (double)(pow(2, quantize_depth*(double)2.6780719051126376521296805705106)*(double)2.5);
            quantize_depth_with_cv_filtered_prev = quantize_depth_with_cv_filtered;
        }
    }
};


