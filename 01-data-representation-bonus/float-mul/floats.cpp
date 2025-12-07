#include "floats.h"
#include "LongInt.hpp"
#include "DynNum.hpp"
#include <vector>
#include <algorithm>
#include <cmath>
#include <bit>
#include <cstdio>
#include <cstring>
#include <string>
#include <cctype>

using Uint32BigInt = DynamicLongInt<false, uint32_t>;
using DecimalType = DynNum<>;

Uint32BigInt modify_bit_width(const Uint32BigInt& source, int target_len) {
  if (source.get_digit_count() != target_len) {
    Uint32BigInt dest(target_len, (uint32_t)0);
    int common_len = source.get_digit_count();
    if (common_len > target_len) common_len = target_len;

    if (common_len > 0) {
      std::memcpy(dest.get_digits(), source.get_digits(), common_len * sizeof(uint32_t));
    }
    return dest;
  }
  return source;
}

int find_highest_set_bit(const Uint32BigInt& value) {
  if (!value.is_zero()) {
    int cap = value.get_digit_count() << 5;
    int leading = value.countl_zero();
    return cap - leading - 1;
  }
  return -1;
}

Uint32BigInt load_bigint_from_raw(const void* buffer, int bit_limit) {
  if (bit_limit != 0) {
    int word_count = (bit_limit + 31) >> 5;
    Uint32BigInt wrapper(word_count, (uint32_t)0);
    int byte_len = (bit_limit + 7) >> 3;
    std::memcpy(wrapper.get_digits(), buffer, byte_len);

    int partial = bit_limit & 31;
    if (partial) {
      wrapper.get_digits()[word_count - 1] &= ((1U << partial) - 1);
    }
    return wrapper;
  }
  return Uint32BigInt(1, (uint32_t)0);
}

void store_bigint_to_raw(const Uint32BigInt& source, void* buffer, int bit_limit) {
  if (buffer) {
    int total_bytes = (bit_limit + 7) >> 3;
    std::memset(buffer, 0, total_bytes);
    int used_bytes = source.get_digit_count() * sizeof(uint32_t);
    int copy_bytes = total_bytes;
    if (used_bytes < total_bytes) copy_bytes = used_bytes;
    std::memcpy(buffer, source.get_digits(), copy_bytes);
  }
}

Uint32BigInt perform_division(Uint32BigInt num, const Uint32BigInt& den, bool& remainder_exists) {
  int max_len = num.get_digit_count();
  if (den.get_digit_count() > max_len) max_len = den.get_digit_count();

  num = modify_bit_width(num, max_len);
  Uint32BigInt den_adj = modify_bit_width(den, max_len);

  remainder_exists = false;

  if (den_adj.is_zero()) return Uint32BigInt(1, (uint32_t)0);

  if (num < den_adj) {
    if (!num.is_zero()) remainder_exists = true;
    return Uint32BigInt(1, (uint32_t)0);
  }

  Uint32BigInt result_q(max_len, (uint32_t)0);

  int idx_n = find_highest_set_bit(num);
  int idx_d = find_highest_set_bit(den_adj);
  int offset = idx_n - idx_d;

  Uint32BigInt den_shifted = den_adj;
  den_shifted <<= offset;

  int iter = offset;
  while (iter >= 0) {
    if (num >= den_shifted) {
      num -= den_shifted;
      int w_idx = iter >> 5;
      int b_idx = iter & 31;
      if (w_idx < max_len) {
        result_q.get_digits()[w_idx] |= (1U << b_idx);
      }
    }
    den_shifted >>= 1;
    --iter;
  }

  if (!num.is_zero()) remainder_exists = true;
  return result_q;
}

struct UnpackedData {
    bool is_neg;
    int64_t exp_val;
    Uint32BigInt frac_val;
    bool flag_nan;
    bool flag_inf;
    bool flag_zero;

    UnpackedData() : is_neg(false), exp_val(0), frac_val(1, (uint32_t)0),
                     flag_nan(false), flag_inf(false), flag_zero(false) {}
};

class InternalState {
public:
    bool negative;
    Uint32BigInt raw_exp;
    Uint32BigInt raw_man;
    int m_bits;
    int e_bits;

    InternalState(int e, int m)
            : negative(false),
              raw_exp(1, (uint32_t)0),
              raw_man(1, (uint32_t)0),
              m_bits(m), e_bits(e)
    {}

    UnpackedData unpack() const {
      UnpackedData data;
      data.is_neg = negative;

      int e_words = (e_bits + 31) >> 5;
      int m_words = (m_bits + 32) >> 5;

      Uint32BigInt unity(1, (uint32_t)1);
      Uint32BigInt e_max = modify_bit_width(unity, e_words);
      e_max <<= e_bits;
      e_max -= unity;

      Uint32BigInt e_bias = modify_bit_width(unity, e_words);
      e_bias <<= (e_bits - 1);
      e_bias -= unity;

      Uint32BigInt e_curr = modify_bit_width(raw_exp, e_words);

      if (e_curr == e_max) {
        if (raw_man.is_zero()) data.flag_inf = true;
        else data.flag_nan = true;
        return data;
      }

      if (!e_curr.is_zero()) {
        int64_t val_e = (int64_t)(unsigned long long)e_curr;
        int64_t val_bias = (int64_t)(unsigned long long)e_bias;
        data.exp_val = val_e - val_bias;

        Uint32BigInt man_tmp = modify_bit_width(raw_man, m_words);
        int w_idx = m_bits >> 5;
        int b_idx = m_bits & 31;
        if (w_idx < man_tmp.get_digit_count()) {
          man_tmp.get_digits()[w_idx] |= (1U << b_idx);
        }
        data.frac_val = man_tmp;
      } else {
        if (!raw_man.is_zero()) {
          Uint32BigInt man_tmp = modify_bit_width(raw_man, m_words);
          int top_bit = find_highest_set_bit(man_tmp);
          int adj = m_bits - top_bit;
          man_tmp <<= adj;

          data.frac_val = man_tmp;
          int64_t val_bias = (int64_t)(unsigned long long)e_bias;
          data.exp_val = (1 - val_bias) - adj;
        } else {
          data.flag_zero = true;
          data.frac_val = Uint32BigInt(1, (uint32_t)0);
        }
      }
      return data;
    }

    void pack(UnpackedData input) {
      negative = input.is_neg;
      int e_word_cnt = (e_bits + 31) >> 5;
      Uint32BigInt unity(1, (uint32_t)1);

      Uint32BigInt limit_exp = modify_bit_width(unity, e_word_cnt);
      limit_exp <<= e_bits;
      limit_exp -= unity;

      if (!input.flag_nan) {
        if (!input.flag_inf) {
          if (!input.flag_zero && !input.frac_val.is_zero()) {
            Uint32BigInt man_curr = input.frac_val;
            int64_t exp_curr = input.exp_val;
            int top = find_highest_set_bit(man_curr);

            if (top < m_bits) {
              int diff = m_bits - top;
              man_curr <<= diff;
              exp_curr -= diff;
            }

            Uint32BigInt val_bias = modify_bit_width(unity, e_word_cnt);
            val_bias <<= (e_bits - 1);
            val_bias -= unity;
            int64_t bias_lng = (int64_t)(unsigned long long)val_bias;
            int64_t final_e = exp_curr + bias_lng;

            int shift_amt = 0;

            if (find_highest_set_bit(man_curr) > m_bits) {
              int delta = find_highest_set_bit(man_curr) - m_bits;
              shift_amt += delta;
              final_e += delta;
            }

            bool subnormal = false;
            if (final_e <= 0) {
              subnormal = true;
              shift_amt += (1 - final_e);
              final_e = 0;
            }

            if (shift_amt > 0) {
              int g_pos = shift_amt - 1;
              bool bit_g = false;
              bool bit_s = false;

              int w_g = g_pos >> 5;
              int b_g = g_pos & 31;

              if (w_g < man_curr.get_digit_count()) {
                if ((man_curr.get_digits()[w_g] >> b_g) & 1U) bit_g = true;
              }

              int w_check = 0;
              while (w_check < w_g && w_check < man_curr.get_digit_count()) {
                if (man_curr.get_digits()[w_check] != 0) {
                  bit_s = true;
                  break;
                }
                w_check++;
              }

              if (!bit_s && w_g < man_curr.get_digit_count()) {
                uint32_t lower_mask = (1U << b_g) - 1;
                if ((man_curr.get_digits()[w_g] & lower_mask) != 0) bit_s = true;
              }

              int bit_total = man_curr.get_digit_count() << 5;
              if (shift_amt < bit_total) {
                if ((shift_amt & 31) != 0) {
                  man_curr >>= shift_amt;
                } else {
                  man_curr >>= (shift_amt - 1);
                  man_curr >>= 1;
                }
              } else {
                man_curr = Uint32BigInt(1, (uint32_t)0);
              }

              bool do_inc = false;
              if (bit_g) {
                if (!bit_s) {
                  if (!man_curr.is_even()) do_inc = true;
                } else {
                  do_inc = true;
                }
              }

              if (do_inc) {
                Uint32BigInt adder = modify_bit_width(unity, man_curr.get_digit_count());
                man_curr += adder;
                if (!subnormal) {
                  if (find_highest_set_bit(man_curr) > m_bits) {
                    man_curr >>= 1;
                    final_e++;
                  }
                } else {
                  if (find_highest_set_bit(man_curr) == m_bits) final_e = 1;
                }
              }
            }

            Uint32BigInt cap_e = modify_bit_width(unity, e_word_cnt);
            cap_e <<= e_bits;
            cap_e -= unity;

            if ((unsigned long long)final_e < (unsigned long long)cap_e) {
              raw_exp = modify_bit_width(Uint32BigInt(1, (uint32_t)0), e_word_cnt);
              raw_exp.get_digits()[0] = (uint32_t)(final_e & 0xFFFFFFFF);
              if (e_word_cnt > 1) raw_exp.get_digits()[1] = (uint32_t)((final_e >> 32) & 0xFFFFFFFF);

              if (final_e > 0) {
                int w_clr = m_bits >> 5;
                int b_clr = m_bits & 31;
                if (w_clr < man_curr.get_digit_count()) {
                  man_curr.get_digits()[w_clr] &= ~(1U << b_clr);
                }
              }
              raw_man = man_curr;
            } else {
              raw_exp = limit_exp;
              raw_man = Uint32BigInt(1, (uint32_t)0);
            }
          } else {
            raw_exp = Uint32BigInt(1, (uint32_t)0);
            raw_man = Uint32BigInt(1, (uint32_t)0);
          }
        } else {
          raw_exp = limit_exp;
          raw_man = Uint32BigInt(1, (uint32_t)0);
        }
      } else {
        raw_exp = limit_exp;
        int len = (m_bits + 31) >> 5;
        raw_man = modify_bit_width(unity, len);
        int shift_nan = (m_bits > 0) ? m_bits - 1 : 0;
        raw_man <<= shift_nan;
      }
    }
};

static InternalState* unwrap(Float* f) { return static_cast<InternalState*>(f->internal); }
static const InternalState* unwrap_const(const Float* f) { return static_cast<const InternalState*>(f->internal); }

DecimalType calc_pow2(int exponent) {
  if (exponent < 0) return DecimalType("0.5").binpow(-exponent);
  return DecimalType("2").binpow(exponent);
}

DecimalType convert_bigint_dec(const Uint32BigInt& val) {
  DecimalType accumulator("0");
  DecimalType multiplier("1");
  int bound = val.get_digit_count() << 5;
  int k = 0;
  while (k < bound) {
    if (val.get_digits()[k >> 5] & (1U << (k & 31))) {
      accumulator += multiplier;
    }
    multiplier *= DecimalType("2");
    k++;
  }
  return accumulator;
}

std::string format_decimal(const DecimalType& num) {
  if (!num.digits.empty()) {
    std::string buffer = num.sign ? "-" : "";
    int len = num.digits.size();
    int dot = num.dot_index;

    if (dot < len) {
      if (dot > 0) {
        int i = 0;
        while (i < dot) { buffer += std::to_string(num.digits[i].value); i++; }
        buffer += ".";
        while (i < len) { buffer += std::to_string(num.digits[i].value); i++; }
      } else {
        buffer += "0.";
        buffer.append(-dot, '0');
        for (auto d : num.digits) buffer += std::to_string(d.value);
      }
    } else {
      for (auto d : num.digits) buffer += std::to_string(d.value);
      buffer.append(dot - len, '0');
    }
    return buffer;
  }
  return "0";
}

extern "C" {

int float_init(Float* self, int exponent_bits, int mantissa_bits) {
  if (self == nullptr) return 0;
  if (self->internal != nullptr) {
    delete unwrap(self);
    self->internal = nullptr;
  }
  try {
    self->internal = new InternalState(exponent_bits, mantissa_bits);
  } catch (...) {
    return 0;
  }
  return 1;
}

void float_destroy(Float* self) {
  if (self && self->internal) {
    delete unwrap(self);
    self->internal = nullptr;
  }
}

int float_get_exponent_bits(Float* self) { return unwrap(self)->e_bits; }
int float_get_mantissa_bits(Float* self) { return unwrap(self)->m_bits; }
bool float_get_sign(const Float* self) { return unwrap_const(self)->negative; }

void float_get_exponent(const Float* self, void* target) {
  const InternalState* ptr = unwrap_const(self);
  store_bigint_to_raw(ptr->raw_exp, target, ptr->e_bits);
}

void float_get_mantissa(const Float* self, void* target) {
  const InternalState* ptr = unwrap_const(self);
  store_bigint_to_raw(ptr->raw_man, target, ptr->m_bits);
}

void float_set_sign(Float* self, bool sign) { unwrap(self)->negative = sign; }

void float_set_exponent(Float* self, const void* exponent) {
  InternalState* ptr = unwrap(self);
  ptr->raw_exp = load_bigint_from_raw(exponent, ptr->e_bits);
}

void float_set_mantissa(Float* self, const void* mantissa) {
  InternalState* ptr = unwrap(self);
  ptr->raw_man = load_bigint_from_raw(mantissa, ptr->m_bits);
}

void float_add(Float* result, const Float* a, const Float* b) {
  InternalState* out_ptr = unwrap(result);
  UnpackedData lhs = unwrap_const(a)->unpack();
  UnpackedData rhs = unwrap_const(b)->unpack();
  UnpackedData final_res;

  if (lhs.flag_nan || rhs.flag_nan) {
    final_res.flag_nan = true;
    out_ptr->pack(final_res);
    return;
  }
  if (lhs.flag_inf && rhs.flag_inf) {
    if (lhs.is_neg != rhs.is_neg) final_res.flag_nan = true;
    else { final_res.flag_inf = true; final_res.is_neg = lhs.is_neg; }
    out_ptr->pack(final_res);
    return;
  }

  if (lhs.flag_inf) { out_ptr->pack(lhs); return; }
  if (rhs.flag_inf) { out_ptr->pack(rhs); return; }
  if (lhs.flag_zero) { out_ptr->pack(rhs); return; }
  if (rhs.flag_zero) { out_ptr->pack(lhs); return; }

  int64_t delta_e = lhs.exp_val - rhs.exp_val;
  if (delta_e < 0) delta_e = -delta_e;

  int w_cnt = std::max(lhs.frac_val.get_digit_count(), rhs.frac_val.get_digit_count()) << 5;
  int req_w = (w_cnt + delta_e + 64) >> 5;

  lhs.frac_val = modify_bit_width(lhs.frac_val, req_w);
  rhs.frac_val = modify_bit_width(rhs.frac_val, req_w);

  if (lhs.exp_val > rhs.exp_val) {
    lhs.frac_val <<= (int)delta_e;
    lhs.exp_val = rhs.exp_val;
  } else if (rhs.exp_val > lhs.exp_val) {
    rhs.frac_val <<= (int)delta_e;
    rhs.exp_val = lhs.exp_val;
  }

  if (lhs.is_neg == rhs.is_neg) {
    final_res.frac_val = lhs.frac_val + rhs.frac_val;
    final_res.is_neg = lhs.is_neg;
  } else {
    if (lhs.frac_val > rhs.frac_val) {
      final_res.frac_val = lhs.frac_val - rhs.frac_val;
      final_res.is_neg = lhs.is_neg;
    } else if (rhs.frac_val > lhs.frac_val) {
      final_res.frac_val = rhs.frac_val - lhs.frac_val;
      final_res.is_neg = rhs.is_neg;
    } else {
      final_res.flag_zero = true;
      out_ptr->pack(final_res);
      return;
    }
  }
  final_res.exp_val = lhs.exp_val;
  out_ptr->pack(final_res);
}

void float_sub(Float* result, const Float* a, const Float* b) {
  InternalState* temp_state = new InternalState(unwrap_const(b)->e_bits, unwrap_const(b)->m_bits);
  temp_state->negative = !unwrap_const(b)->negative;
  temp_state->raw_exp = unwrap_const(b)->raw_exp;
  temp_state->raw_man = unwrap_const(b)->raw_man;
  Float wrapper = { temp_state };
  float_add(result, a, &wrapper);
  delete temp_state;
}

void float_mul(Float* result, const Float* a, const Float* b) {
  InternalState* ptr = unwrap(result);
  UnpackedData u_a = unwrap_const(a)->unpack();
  UnpackedData u_b = unwrap_const(b)->unpack();
  UnpackedData u_res;

  if (u_a.flag_nan || u_b.flag_nan) {
    u_res.flag_nan = true;
    ptr->pack(u_res);
    return;
  }

  bool inf_a = u_a.flag_inf;
  bool inf_b = u_b.flag_inf;
  bool zero_a = u_a.flag_zero;
  bool zero_b = u_b.flag_zero;

  if (inf_a || inf_b) {
    if (zero_a || zero_b) u_res.flag_nan = true;
    else {
      u_res.flag_inf = true;
      u_res.is_neg = u_a.is_neg ^ u_b.is_neg;
    }
    ptr->pack(u_res);
    return;
  }

  if (zero_a || zero_b) {
    u_res.flag_zero = true;
    u_res.is_neg = u_a.is_neg ^ u_b.is_neg;
    ptr->pack(u_res);
    return;
  }

  int expanded_len = u_a.frac_val.get_digit_count() + u_b.frac_val.get_digit_count() + 2;
  u_a.frac_val = modify_bit_width(u_a.frac_val, expanded_len);
  u_b.frac_val = modify_bit_width(u_b.frac_val, expanded_len);

  u_res.frac_val = u_a.frac_val * u_b.frac_val;
  u_res.exp_val = u_a.exp_val + u_b.exp_val - ptr->m_bits;
  u_res.is_neg = u_a.is_neg ^ u_b.is_neg;

  ptr->pack(u_res);
}

void float_div(Float* result, const Float* a, const Float* b) {
  InternalState* ptr = unwrap(result);
  UnpackedData u_a = unwrap_const(a)->unpack();
  UnpackedData u_b = unwrap_const(b)->unpack();
  UnpackedData u_res;

  if (u_a.flag_nan || u_b.flag_nan) {
    u_res.flag_nan = true;
    ptr->pack(u_res);
    return;
  }

  if (u_a.flag_inf) {
    if (!u_b.flag_inf) {
      u_res.flag_inf = true;
      u_res.is_neg = u_a.is_neg ^ u_b.is_neg;
    } else {
      u_res.flag_nan = true;
    }
    ptr->pack(u_res);
    return;
  }

  if (u_b.flag_zero) {
    if (!u_a.flag_zero) {
      u_res.flag_inf = true;
      u_res.is_neg = u_a.is_neg ^ u_b.is_neg;
    } else {
      u_res.flag_nan = true;
    }
    ptr->pack(u_res);
    return;
  }

  if (u_a.flag_zero) {
    u_res.flag_zero = true;
    u_res.is_neg = u_a.is_neg ^ u_b.is_neg;
    ptr->pack(u_res);
    return;
  }

  if (u_b.flag_inf) {
    u_res.flag_zero = true;
    u_res.is_neg = u_a.is_neg ^ u_b.is_neg;
    ptr->pack(u_res);
    return;
  }

  int base_shift = ptr->m_bits + 5;
  int needed = u_a.frac_val.get_digit_count() + (base_shift >> 5) + 2;
  int dim = u_b.frac_val.get_digit_count() + 1;
  if (needed > dim) dim = needed;

  Uint32BigInt num = modify_bit_width(u_a.frac_val, dim);
  Uint32BigInt den = modify_bit_width(u_b.frac_val, dim);

  num <<= base_shift;

  bool rem = false;
  u_res.frac_val = perform_division(num, den, rem);

  if (rem) {
    u_res.frac_val.get_digits()[0] |= 1;
  }

  u_res.exp_val = u_a.exp_val - u_b.exp_val - base_shift + ptr->m_bits;
  u_res.is_neg = u_a.is_neg ^ u_b.is_neg;
  ptr->pack(u_res);
}

void float_next(Float* self) {
  if (self == nullptr || self->internal == nullptr) return;
  InternalState* st = unwrap(self);
  int e_len = (st->e_bits + 31) >> 5;
  int m_len = (st->m_bits + 31) >> 5;

  st->raw_exp = modify_bit_width(st->raw_exp, e_len);
  st->raw_man = modify_bit_width(st->raw_man, m_len);

  Uint32BigInt unit(1, 1);
  Uint32BigInt cap_exp = modify_bit_width(unit, e_len);
  cap_exp <<= st->e_bits;
  cap_exp -= unit;

  bool is_max_e = (st->raw_exp == cap_exp);
  bool is_zero_m = st->raw_man.is_zero();

  if (is_max_e && !is_zero_m) return;
  if (is_max_e && is_zero_m && !st->negative) return;

  if (st->negative && st->raw_exp.is_zero() && is_zero_m) {
    st->negative = false;
    return;
  }

  if (!st->negative) {
    Uint32BigInt add_v = modify_bit_width(unit, st->raw_man.get_digit_count());
    st->raw_man += add_v;
    if (find_highest_set_bit(st->raw_man) >= st->m_bits) {
      st->raw_man = Uint32BigInt(1, 0);
      Uint32BigInt add_e = modify_bit_width(unit, st->raw_exp.get_digit_count());
      st->raw_exp += add_e;
    }
  } else {
    if (!is_zero_m) {
      Uint32BigInt sub_v = modify_bit_width(unit, st->raw_man.get_digit_count());
      st->raw_man -= sub_v;
    } else {
      Uint32BigInt sub_e = modify_bit_width(unit, st->raw_exp.get_digit_count());
      st->raw_exp -= sub_e;
      Uint32BigInt cap_man = modify_bit_width(unit, m_len);
      cap_man <<= st->m_bits;
      cap_man -= unit;
      st->raw_man = cap_man;
    }
  }
}

void float_prev(Float* self) {
  if (self == nullptr || self->internal == nullptr) return;
  InternalState* st = unwrap(self);
  int e_len = (st->e_bits + 31) >> 5;
  int m_len = (st->m_bits + 31) >> 5;

  st->raw_exp = modify_bit_width(st->raw_exp, e_len);
  st->raw_man = modify_bit_width(st->raw_man, m_len);

  Uint32BigInt unit(1, 1);
  Uint32BigInt cap_exp = modify_bit_width(unit, e_len);
  cap_exp <<= st->e_bits;
  cap_exp -= unit;

  bool is_max_e = (st->raw_exp == cap_exp);
  bool is_zero_m = st->raw_man.is_zero();

  if (is_max_e && !is_zero_m) return;
  if (is_max_e && is_zero_m && st->negative) return;

  if (!st->negative && st->raw_exp.is_zero() && is_zero_m) {
    st->negative = true;
    return;
  }

  if (st->negative) {
    Uint32BigInt add_v = modify_bit_width(unit, st->raw_man.get_digit_count());
    st->raw_man += add_v;
    if (find_highest_set_bit(st->raw_man) >= st->m_bits) {
      st->raw_man = Uint32BigInt(1, 0);
      Uint32BigInt add_e = modify_bit_width(unit, st->raw_exp.get_digit_count());
      st->raw_exp += add_e;
    }
  } else {
    if (!is_zero_m) {
      Uint32BigInt sub_v = modify_bit_width(unit, st->raw_man.get_digit_count());
      st->raw_man -= sub_v;
    } else {
      Uint32BigInt sub_e = modify_bit_width(unit, st->raw_exp.get_digit_count());
      st->raw_exp -= sub_e;
      Uint32BigInt cap_man = modify_bit_width(unit, m_len);
      cap_man <<= st->m_bits;
      cap_man -= unit;
      st->raw_man = cap_man;
    }
  }
}

void float_parse(Float* self, const char* string) {
  if (!self || !self->internal || !string) return;
  std::string text(string);
  std::transform(text.begin(), text.end(), text.begin(), [](unsigned char c){ return std::tolower(c); });
  InternalState* ptr = unwrap(self);
  UnpackedData out_d;

  if (text.find("nan") != std::string::npos) {
    out_d.flag_nan = true; ptr->pack(out_d); return;
  }
  if (text.find("inf") != std::string::npos) {
    out_d.flag_inf = true;
    if (text.find("-") != std::string::npos) out_d.is_neg = true;
    ptr->pack(out_d); return;
  }

  DecimalType val(text.c_str());

  if (val.sign) {
    out_d.is_neg = true;
    val.sign = false;
  } else {
    if (val.is_zero()) {
      const char* scanner = string;
      while (std::isspace(*scanner)) scanner++;
      if (*scanner == '-') out_d.is_neg = true;
    }
  }

  if (val.is_zero()) {
    out_d.flag_zero = true;
    ptr->pack(out_d);
    return;
  }

  int64_t bias_v = (1LL << (ptr->e_bits - 1)) - 1;
  int prec = ptr->m_bits;

  DecimalType cap_val = calc_pow2((int)bias_v) * (DecimalType("2") - calc_pow2(-prec));

  if (val > cap_val) {
    out_d.flag_inf = true;
    ptr->pack(out_d);
    return;
  }

  int64_t approx = (ptr->e_bits < 30) ? (1LL << (ptr->e_bits - 1)) + ptr->m_bits + 100 : 200000;
  int lo = -(int)approx, hi = (int)approx;
  int best_k = lo;

  while (hi >= lo) {
    int mid = (lo + hi) >> 1;
    if (calc_pow2(mid) <= val) {
      best_k = mid;
      lo = mid + 1;
    } else {
      hi = mid - 1;
    }
  }

  int64_t raw_e = best_k + bias_v;
  int64_t q_fact;

  if (raw_e < 1) {
    q_fact = 1 - bias_v - prec;
  } else {
    q_fact = raw_e - bias_v - prec;
  }

  DecimalType scaled = val * calc_pow2((int)(-q_fact));

  int digit_c = (prec >> 5) + 2;
  Uint32BigInt mant(digit_c, 0);
  DecimalType accu("0");

  int bit_cur = prec + 2;
  DecimalType p_val = calc_pow2(bit_cur);

  int iter_b = bit_cur;
  while (iter_b >= 0) {
    DecimalType cand = accu + p_val;
    if (cand <= scaled) {
      accu = cand;
      int idx_d = iter_b >> 5;
      int idx_b = iter_b & 31;
      if (idx_d < digit_c) mant.get_digits()[idx_d] |= (1U << idx_b);
    }
    p_val = p_val * DecimalType("0.5");
    iter_b--;
  }

  DecimalType gap1 = scaled - accu;
  DecimalType gap2 = (accu + DecimalType("1")) - scaled;

  bool bump = false;
  if (gap1 > gap2) bump = true;
  else if (gap1 == gap2) {
    if ((mant.get_digits()[0] & 1)) bump = true;
  }

  if (bump) {
    Uint32BigInt u1(1, 1);
    u1 = modify_bit_width(u1, mant.get_digit_count());
    mant += u1;
  }

  out_d.frac_val = mant;
  if (raw_e < 1) out_d.exp_val = 1 - bias_v;
  else out_d.exp_val = raw_e - bias_v;

  ptr->pack(out_d);
}

int float_string(const Float* self, char* string, int n) {
  if (!self || !self->internal) return 0;
  UnpackedData d = unwrap_const(self)->unpack();
  InternalState* s = unwrap((Float*)self);

  bool std_fmt = (s->e_bits == 8 && s->m_bits == 23) ||
                 (s->e_bits == 11 && s->m_bits == 52);

  auto copy_helper = [&](const char* src) {
      int l = std::strlen(src);
      if (string && n > 0) {
        int cnt = (l < n) ? l : n;
        std::memcpy(string, src, cnt);
        if (n > l) string[l] = '\0';
      }
      return l;
  };

  if (d.flag_nan) return copy_helper(std_fmt ? "nan" : "NaN");
  if (d.flag_inf) {
    if (std_fmt) return copy_helper(d.is_neg ? "-inf" : "inf");
    else return copy_helper(d.is_neg ? "-Inf" : "Inf");
  }
  if (d.flag_zero) return copy_helper(d.is_neg ? "-0" : "0");

  DecimalType m_dec = convert_bigint_dec(d.frac_val);

  int64_t shift_p = d.exp_val - s->m_bits;
  m_dec = m_dec * calc_pow2((int)shift_p);

  if (d.is_neg) m_dec = m_dec * DecimalType("-1");

  std::string final_s = format_decimal(m_dec);
  return copy_helper(final_s.c_str());
}

}

