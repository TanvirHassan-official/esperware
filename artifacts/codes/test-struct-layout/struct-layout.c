#include <stddef.h>
#include <stdint.h>
#include <string.h>

typedef struct {
  uint8_t kind;
  uint32_t id;
  uint16_t flags;
  uint8_t state;
} Record;

typedef struct {
  unsigned kind : 3;
  unsigned visible : 1;
  unsigned count : 12;
  unsigned code : 16;
} PackedBits;

typedef enum { VALUE_SIGNED, VALUE_UNSIGNED, VALUE_FLOAT } ValueKind;

typedef union {
  int32_t signed_value;
  uint32_t unsigned_value;
  float real_value;
  uint8_t bytes[4];
} ValuePayload;

typedef struct {
  ValueKind kind;
  ValuePayload payload;
} TypedValue;

typedef struct {
  ValueKind kind;
  uint8_t bytes[3];
} TaggedBytes;

uint32_t record_value(const Record *record) {
  return record->id + record->flags + record->kind + record->state;
}

uint32_t bit_value(PackedBits bits) {
  return bits.kind + bits.visible + bits.count + bits.code;
}

uint32_t float_bits(float value) {
  uint32_t bits;
  memcpy(&bits, &value, sizeof(bits));
  return bits;
}

uint32_t typed_value(TypedValue value) {
  switch (value.kind) {
  case VALUE_SIGNED:
    return (uint32_t)value.payload.signed_value;
  case VALUE_UNSIGNED:
    return value.payload.unsigned_value;
  case VALUE_FLOAT:
    return float_bits(value.payload.real_value);
  }
  return 0;
}

size_t record_offsets(void) {
  return sizeof(Record) + offsetof(Record, id) * 3 + offsetof(Record, state);
}

size_t typed_value_size(void) { return sizeof(TypedValue); }
size_t tagged_bytes_size(void) { return sizeof(TaggedBytes); }

int main(int argc, char **argv) {
  Record records[2] = {{1, (uint32_t)argc, 0x12, 3},
                       {2, (unsigned char)argv[0][0], 0x34, 5}};
  PackedBits bits = {5, 1, (unsigned)argc, 0x1234};
  return (int)((record_value(&records[0]) + record_value(&records[1]) +
                bit_value(bits) + record_offsets() +
                typed_value(
                    (TypedValue){VALUE_UNSIGNED, {.unsigned_value = argc}}) +
                typed_value_size() + tagged_bytes_size()) &
               0x7fu);
}
