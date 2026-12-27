float sinf(float x) {
  const float pi = 3.14159265358979323846f;
  const float tau = 6.28318530717958647692f;
  int k = (int)(x * (1.0f / tau));
  x -= (float)k * tau;
  if (x > pi) x -= tau;
  if (x < -pi) x += tau;
  float x2 = x * x;
  return x * (1.0f + x2 * (-1.0f / 6.0f + x2 * (1.0f / 120.0f +
         x2 * (-1.0f / 5040.0f + x2 * (1.0f / 362880.0f +
         x2 * (-1.0f / 39916800.0f))))));
}

float cosf(float x) {
  return sinf(x + 1.57079632679489661923f);
}
