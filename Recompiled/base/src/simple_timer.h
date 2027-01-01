#pragma once

class simple_timer {
    float time;

public:
    explicit simple_timer(float a2)
    {
        this->time = a2;
    }

    simple_timer &operator-=(float t)
    {
        this->time = this->time - t;
        if (this->time < 0.0) {
            this->time = 0.0;
        }

        return (*this);
    }

    simple_timer &operator=(float t)
    {
        this->time = t;
        return (*this);
    }

    float get_time() const
    {
        return this->time;
    }

    bool finished() const
    {
        return this->time <= 0.0;
    }

    bool frame_advance(float a2)
    {
        (*this) -= a2;
        return this->finished();
    }
};
