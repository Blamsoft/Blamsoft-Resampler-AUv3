// Resampler Outputs
// Copyright 2013 Blamsoft, Inc.
class outputs_t {
public:
    // custom_properties
    // cv out values
    double pitch_env_cv;
    double volume_env_cv;
    // constructor
    outputs_t(void) :
        pitch_env_cv(0.0),
        volume_env_cv(0.0)
    {}
    // copy
    void copy(outputs_t *newData) {
        pitch_env_cv = newData->pitch_env_cv;
        volume_env_cv = newData->volume_env_cv;
    }
};


