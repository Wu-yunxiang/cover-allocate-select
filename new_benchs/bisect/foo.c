#include <math.h>
#include <stdio.h>

double f(double x, int which) {
   double y;
   switch (which) {
      case 1: y = x*x - 2; break;
      case 2: y = sin(x); break;
      case 3: y = (x-1)*(x-1)*(x-1); break;
      case 4: y = pow(fabs(x-1), 1.0/3.0); if (x-1 < 0) y = -y; break;
      case 5: y = x*x*x + x + 1.0; break;
      case 6: y = 2.68e-5*x*x + 4.36e-4*x + 1.18e-1 - 86400; break;
      case 7: y = (x >= 1 ? 1 : -1); break;
      case 8: y = fabs(x - 1); break;
      case 9: y = 4*x - 3; break;
      case 10: y = x*x*x*x*x*x - x - 1; break;
      default: y = 0; break;
   }
   return y;
}

double f_prime(double x, int which) {
   double y;
   switch (which) {
      case 1: y = 2*x; break;
      case 2: y = cos(x); break;
      case 3: y = 3*(x-1)*(x-1); break;
      case 4: y = pow(fabs(x-1), -2.0/3.0)/3.0; break;
      case 5: y = 3*x*x + 1; break;
      case 6: y = 2*2.68e-5*x + 4.36e-4; break;
      case 7: y = 0; break;
      case 8: y = (x >= 1) ? 1 : -1; break;
      case 9: y = 4; break;
      case 10: y = 6*x*x*x*x*x - 1; break;
      default: y = 0; break;
   }
   return y;
}

static void print_result(double approx, double error, int num_iters, int converged, double func_approx) {
   (void)approx; (void)error; (void)num_iters; (void)converged; (void)func_approx;
}

double Bisection(double a, double b, double error_tol, int max_iters, int func_i) {
   double m = 0.0;
   double error = 0.0;
   double func_approx = 0.0;
   int iters = 0;
   int converged = 1;
   
   if (f(a, func_i) * f(b, func_i) > 0) {
      return a - b;
   }
   else if (f(a, func_i) == 0) {
      print_result(a, error, iters, converged, func_approx);
      return a;
   }
   else if (f(b, func_i) == 0) {
      print_result(b, error, iters, converged, func_approx);
      return b;
   }

   while (iters < max_iters && (error = fabs(b - a)) > error_tol) {
      iters++;
      m = (a + b) / 2;
      if (f(m, func_i) == 0) {           
            error = 0.0;
            break;
      }
      else if (f(m, func_i) * f(a, func_i) < 0) {
            b = m;
      }
      else {
            a = m;
      }
   }

   if (iters <= 0) {
      return a - b;
   }
   converged = error <= error_tol;
   func_approx = f(m, func_i);
   print_result(m, error, iters, converged, func_approx);

   return m;
}


#ifdef __cplusplus
extern "C" {
#endif

double coverme_target_function(double x0, double x1, double x2, double x3, double x4) {
   int max_iters = (int)x3;
   int func_i = (int)x4;
   
   if (max_iters <= 0) max_iters = 100;
   if (func_i < 1 || func_i > 10) func_i = 1;
   
   return Bisection(x0, x1, x2, max_iters, func_i);
}

#ifdef __cplusplus
}
#endif