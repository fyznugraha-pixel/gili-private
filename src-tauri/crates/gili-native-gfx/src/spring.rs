use std::f32::consts::PI;

#[derive(Debug, Clone, Copy)]
pub struct SpringParams {
    pub response: f32,
    pub damping_ratio: f32,
}

impl SpringParams {
    pub const DEFAULT: Self = Self {
        response: 0.40,
        damping_ratio: 0.80,
    };

    pub const SNAPPY: Self = Self {
        response: 0.28,
        damping_ratio: 0.85,
    };

    pub const BOUNCY: Self = Self {
        response: 0.36,
        damping_ratio: 0.68,
    };
}

#[derive(Debug, Clone, Copy)]
pub struct SpringValue {
    pub value: f32,
    pub velocity: f32,
    pub target: f32,
}

impl SpringValue {
    pub fn settled(val: f32) -> Self {
        Self {
            value: val,
            velocity: 0.0,
            target: val,
        }
    }

    pub fn set_target(&mut self, target: f32, reduced_motion: bool) {
        self.target = target;
        if reduced_motion {
            self.value = target;
            self.velocity = 0.0;
        }
    }

    pub fn is_settled(&self) -> bool {
        (self.target - self.value).abs() < 0.0015 && self.velocity.abs() < 0.004
    }

    pub fn step(&mut self, dt_sec: f32, params: SpringParams, reduced_motion: bool) -> bool {
        if reduced_motion || !self.value.is_finite() || !self.velocity.is_finite() {
            self.value = self.target;
            self.velocity = 0.0;
            return false;
        }
        if self.is_settled() {
            self.value = self.target;
            self.velocity = 0.0;
            return false;
        }
        let total_dt = dt_sec.clamp(0.001, 0.05);
        let substeps = ((total_dt / 0.008).ceil() as usize).clamp(1, 8);
        let dt = total_dt / substeps as f32;
        let omega = (2.0 * PI) / params.response.max(0.08);
        let stiffness = omega * omega;
        let damping = 2.0 * params.damping_ratio.clamp(0.2, 1.5) * omega;

        for _ in 0..substeps {
            let disp = self.value - self.target;
            let accel = -stiffness * disp - damping * self.velocity;
            self.velocity += accel * dt;
            self.value += self.velocity * dt;
        }

        if !self.value.is_finite() || !self.velocity.is_finite() || self.is_settled() {
            self.value = self.target;
            self.velocity = 0.0;
            false
        } else {
            true
        }
    }
}

/// Evaluates CSS cubic-bezier(x1, y1, x2, y2) at normalized progress t in [0, 1].
pub fn cubic_bezier_ease(x1: f32, y1: f32, x2: f32, y2: f32, t: f32) -> f32 {
    let x = t.clamp(0.0, 1.0);
    if x <= 0.0 {
        return 0.0;
    }
    if x >= 1.0 {
        return 1.0;
    }
    let sample_x = |u: f32| -> f32 {
        let inv = 1.0 - u;
        3.0 * inv * inv * u * x1 + 3.0 * inv * u * u * x2 + u * u * u
    };
    let sample_dx = |u: f32| -> f32 {
        let inv = 1.0 - u;
        3.0 * inv * inv * x1 + 6.0 * inv * u * (x2 - x1) + 3.0 * u * u * (1.0 - x2)
    };
    let sample_y = |u: f32| -> f32 {
        let inv = 1.0 - u;
        3.0 * inv * inv * u * y1 + 3.0 * inv * u * u * y2 + u * u * u
    };

    let mut u = x;
    for _ in 0..6 {
        let err = sample_x(u) - x;
        let d = sample_dx(u);
        if err.abs() < 1e-5 || d.abs() < 1e-6 {
            break;
        }
        u = (u - err / d).clamp(0.0, 1.0);
    }
    sample_y(u)
}
