#pragma once

#include <pthread.h>
#include <stdint.h>
#include <stdatomic.h>
#include <stddef.h>
#include <stdbool.h>
#include <stdlib.h>

#include "wait.h"

const double cmp_eps = 1e-8;
const double eps = 1e-7;

typedef double field_t;

typedef field_t func_t(field_t);

typedef struct task {
    func_t* func;
    field_t left_bound;
    field_t right_bound;
} task_t;

typedef struct par_integrator {
    size_t threads_num;
    _Atomic(size_t) finished_th;
    _Atomic(field_t)* th_results;
    _Atomic(int)* is_task_load;
    //_Atomic(int)* is_task_ready;
    _Atomic(int)* is_thread_dead;
    task_t* tasks;
    pthread_t* threads;
} par_integrator_t;

typedef struct worker_arg {
    par_integrator_t* par_int;
    size_t thr_num;
} worker_arg_t;


//////////////////////////////////////////

static field_t simpleSimpsonSegment(func_t *fn, field_t a, field_t b) {
  field_t mid = (a + b) * 0.5;
  field_t fa = (*fn)(a);
  field_t fm = (*fn)(mid);
  field_t fb = (*fn)(b);

  field_t h = (b - a);
  field_t part = (fa + 4.0 * fm + fb) * h / 6.0;
  return part;
}

// рекурсивная часть — адаптивный метод Симпсона
// epsLocal — это "бюджет" погрешности на этот отрезок
static field_t adaptivePiece(func_t *fn,
                             field_t a,
                             field_t b,
                             field_t epsLocal,
                             field_t wholeApprox)
{
  field_t mid = (a + b) * 0.5;

  // считаем более детально: ломаем отрезок на две части
  field_t leftApprox  = simpleSimpsonSegment(fn, a,   mid);
  field_t rightApprox = simpleSimpsonSegment(fn, mid, b);

  field_t sumLR = leftApprox + rightApprox;

  // оцениваем, насколько новая оценка отличается от старой
  field_t diff = sumLR - wholeApprox;

  // если локальной точности достаточно, применяем коррекцию
  if (fabs(diff) <= 15.0 * epsLocal) {
    // это "улучшенная" оценка (Ричардсон)
    field_t fixed = sumLR + diff / 15.0;
    return fixed;
  }

  // если нет — делим допуск пополам на каждый подотрезок
  field_t halfEps = epsLocal * 0.5;

  field_t leftBetter  = adaptivePiece(fn, a,   mid, halfEps, leftApprox);
  field_t rightBetter = adaptivePiece(fn, mid, b,   halfEps, rightApprox);

  return leftBetter + rightBetter;
}

field_t fast_int(func_t *func, field_t left_bound, field_t right_bound) {
  // базовый случай: интеграл по отрезку нулевой длины
  if (left_bound == right_bound) {
    return 0.0;
  }

  // здесь можно было бы assert, но пока просто обработаем
  field_t sign = 1.0;
  if (left_bound > right_bound) {
    field_t tmp = left_bound;
    left_bound = right_bound;
    right_bound = tmp;
    sign = -1.0;
  }

  // целевая итоговая точность //    5857863651
  const field_t eps = 1e-9;

  field_t a = left_bound;
  field_t b = right_bound;

  // первая "грубая" оценка по всему интервалу
  field_t firstApprox = simpleSimpsonSegment(func, a, b);

  // запускаем адаптивную схему, передаем ей весь "бюджет" eps
  field_t integralValue = adaptivePiece(func, a, b, eps, firstApprox);

  // если границы меняли местами, то нужно вернуть знак обратно
  field_t finalResult = integralValue * sign;

  return finalResult;
}

//////////////////////////////////////////


void* thread_worker(void* arg) {
  worker_arg_t* worker_arg = (worker_arg_t*)arg;
  par_integrator_t* par_int = worker_arg->par_int;
  size_t thr_num = worker_arg->thr_num;
  free(worker_arg);

  for (; !atomic_load(par_int->is_thread_dead + thr_num);) {

    do {
      atomic_wait(par_int->is_task_load + thr_num, false);
    } while (!atomic_load(par_int->is_task_load + thr_num));

    if (atomic_load(par_int->is_thread_dead + thr_num)) {
      return NULL;
    }

    field_t result = fast_int(par_int->tasks[thr_num].func,
                              par_int->tasks[thr_num].left_bound,
                              par_int->tasks[thr_num].right_bound);

    //atomic_store(par_int->is_task_ready + thr_num, true);
    ++par_int->finished_th;
    atomic_store(par_int->th_results + thr_num, result);
    atomic_store(par_int->is_task_load + thr_num, false);
  }


}

int par_integrator_init(par_integrator_t* self, size_t threads_num) {
  self->threads_num = threads_num;
  self->finished_th = 0;
  self->th_results = calloc(threads_num, sizeof(_Atomic(field_t)));
  self->is_task_load = calloc(threads_num, sizeof(_Atomic(int)));
  self->threads = calloc(threads_num, sizeof(pthread_t)); //task_t
  self->tasks = malloc(threads_num * sizeof(task_t));
  //self->is_task_ready = calloc(threads_num, sizeof(_Atomic(int)));
  //is_thread_dead
  self->is_thread_dead = calloc(threads_num, sizeof(_Atomic(int)));
  /*
      size_t threads_num;
  _Atomic(size_t) finished_th;
  _Atomic(field_t*) th_results;
  _Atomic(bool*) is_task_load;
  _Atomic(bool*) is_task_ready;
  _Atomic(bool*) is_thread_dead;
  task_t* tasks;
  pthread_t* threads;
  */
  for (size_t i = 0; i < threads_num; ++i) {
    worker_arg_t* worker_arg = malloc(sizeof(worker_arg_t));
    worker_arg->par_int = self;
    worker_arg->thr_num = i;
    pthread_create((self->threads + i), NULL,
                   thread_worker, worker_arg);
  }

  return 0;
}

int par_integrator_start_calc(par_integrator_t *self, func_t *func,
                              field_t left_bound, field_t right_bound) {
  field_t step = (right_bound - left_bound) / self->threads_num;
  field_t cur_r_bound = left_bound + step;

  for (size_t i = 0; i < self->threads_num; cur_r_bound += step, ++i) {
    (self->tasks + i)->func = func;
    (self->tasks + i)->left_bound = cur_r_bound - step;
    (self->tasks + i)->right_bound = cur_r_bound;

    atomic_store(self->is_task_load + i, true);
    atomic_notify_one(self->is_task_load + i);
  }


  return 0;
}

int par_integrator_get_result(par_integrator_t *self, field_t *result) {

  *result = 0;
  for (; atomic_load(&self->finished_th) != self->threads_num;) {} // ???

  for (size_t i = 0; i < self->threads_num; ++i) {
    *result += atomic_load(self->th_results + i);
  }
  atomic_store(&self->finished_th, 0);

  return 0;
}

int par_integrator_destroy(par_integrator_t *self) {
  for (size_t i = 0; i < self->threads_num; ++i) {
    atomic_store(self->is_thread_dead + i, true);
    atomic_store(self->is_task_load + i, true);
    atomic_notify_one(self->is_task_load + i);
  }

  for (size_t i = 0; i < self->threads_num; ++i) {
    pthread_join(self->threads[i], NULL);
  }

  /*
  size_t threads_num;
  _Atomic(size_t) finished_th;
  _Atomic(field_t)* th_results;
  _Atomic(bool)* is_task_load;
  _Atomic(bool)* is_thread_dead;
  task_t* tasks;
  pthread_t* threads;
  */

  self->threads_num = 0;
  self->finished_th = 0;
  free(self->th_results); //
  free(self->is_task_load); //
  free(self->is_thread_dead);
  free(self->tasks);
  free(self->threads);//
  //free(self->is_task_ready);

  self->th_results = NULL;
  self->is_task_load = NULL;
  self->is_thread_dead = NULL;
  self->tasks = NULL;
  self->threads = NULL;
  return 0;
}
