#pragma once


#include "uint_definitions.h"


class PhysicsEngine {
    public:
       i64 x;
       i64 y;
       i64 x_accel;
       i64 y_accel;
       i64 x_accel_add;
       i64 y_accel_add;

       void advance_x(void);
       void advance_y(void);
}