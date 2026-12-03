# Hướng dẫn sử dụng proto

Tài liệu này mô tả cách tích hợp và sử dụng thư viện `proto`. Tham khảo [README.md](README.md) để xem tổng quan và danh sách API.

---

## 1. Ý tưởng

`proto` cho phép viết một hàm có thể **dừng giữa chừng** (chờ điều kiện, nhường CPU) rồi **chạy tiếp từ đúng chỗ đó** ở lần gọi sau. Mỗi lần gọi hàm, hàm chạy từ đầu, nhưng nhờ `proto_begin()` nó nhảy thẳng đến vị trí đã dừng.

Vì vậy:

- Không cần stack riêng cho từng luồng. Mỗi luồng chỉ tốn một `proto_t` (kích thước bằng `jmp_t`).
- Vòng lặp chính (super-loop, timer, state machine) gọi hàm protothread liên tục cho đến khi nó kết thúc.

---

## 2. Tích hợp vào project

Cần đưa vào build:

- `proto.h`, `jmp.h` (header)
- `proto.c` (phải được biên dịch và link; chứa các hàm `proto_init`, `proto_schedule`, `proto_is_active`, `jmp_init`)

Ví dụ:

```sh
gcc -std=c99 -Wall -c proto.c
```

Cảnh báo `-Wimplicit-fallthrough` khi dùng `proto_yield` hoặc `proto_wait_until` là bình thường, vì macro dựa trên nhãn `case` bên trong `switch`.

---

## 3. Các khái niệm cơ bản

### 3.1. Điều khiển protothread

Mỗi protothread có một struct điều khiển `proto_t`. Struct này phải được lưu **ngoài hàm** (trong struct ngữ cảnh, biến toàn cục hoặc biến `static`).

```c
typedef struct {
    proto_t pt;   /* bắt buộc: trạng thái của protothread */
    int counter;  /* biến cần giữ giá trị qua các lần dừng */
} my_ctx_t;
```

### 3.2. Khai báo hàm protothread

```c
static proto_sequence(my_task(my_ctx_t *ctx)) {
    proto_begin(&ctx->pt);
    /* ... nội dung ... */
    proto_end(&ctx->pt);
}
```

- `proto_sequence(decl)` đơn giản là `char decl`. Hàm trả về trạng thái (xem mục 3.4).
- `proto_begin(pt)` và `proto_end(pt)` **phải đi cặp**. `proto_begin` mở một khối `{` và một `switch`, `proto_end` đóng chúng.

### 3.3. Lập lịch

```c
while (proto_schedule(my_task(&ctx))) {
    /* protothread còn chạy: làm việc khác, cập nhật tick, ... */
}
/* ở đây protothread đã kết thúc */
```

`proto_schedule(status)` nhận giá trị trả về của hàm protothread và trả về khác 0 nếu protothread vẫn đang hoạt động.

Trước lần đầu sử dụng, phải khởi tạo:

```c
proto_init(&ctx.pt);
```

### 3.4. Trạng thái trả về

| Hằng số | Giá trị | Ý nghĩa |
| :--- | :---: | :--- |
| `PROTO_STATE_WAITING` | 0 | Đang chờ điều kiện (`proto_wait_*`). Hoạt động. |
| `PROTO_STATE_YIELDED` | 3 | Vừa nhường CPU (`proto_yield*`). Hoạt động. |
| `PROTO_STATE_EXITED` | 1 | Thoát sớm bằng `proto_exit()`. Không hoạt động. |
| `PROTO_STATE_ENDED` | 2 | Chạy hết đến `proto_end()`. Không hoạt động. |

`proto_is_active()` trả về khác 0 khi trạng thái là `WAITING` hoặc `YIELDED`.

---

## 4. Các macro điều khiển

Tất cả macro (trừ `proto_sequence`, `proto_init`, `proto_schedule`) chỉ dùng **bên trong** hàm protothread, vì chúng `return` từ hàm đó.

### 4.1. `proto_wait_until(pt, cond)`

Chặn protothread cho đến khi `cond` đúng. Mỗi lần gọi lại, nếu `cond` vẫn sai thì trả về `WAITING`.

```c
proto_wait_until(&ctx->pt, ctx->ack_received);
```

### 4.2. `proto_wait_while(pt, cond)`

Ngược lại với `proto_wait_until`: chờ khi `cond` còn đúng.

```c
proto_wait_while(&ctx->pt, ctx->busy);
```

### 4.3. `proto_yield(pt)`

Nhường CPU cho vòng lặp chính. Lần gọi sau sẽ tiếp tục ngay sau `proto_yield`.

```c
proto_yield(&ctx->pt);
```

### 4.4. `proto_yield_until(pt, cond)`

Nhường CPU liên tục cho đến khi `cond` đúng.

> Lưu ý: macro được định nghĩa là `do { proto_yield } while(!(cond))`, nên **luôn nhường ít nhất một lần**, kể cả khi `cond` đã đúng ngay từ đầu.

```c
proto_yield_until(&ctx->pt, ctx->ready);
```

### 4.5. `proto_wait_sequence(pt, child_call)`

Chặn cho đến khi protothread con kết thúc. Tham số thứ hai là **lời gọi hàm** con, không phải con trỏ. Con phải được khởi tạo trước bằng `proto_init()`.

```c
proto_init(&child_ctx.pt);
proto_wait_sequence(&ctx->pt, child_task(&child_ctx));
```

### 4.6. `proto_spawn(pt, child_pt, child_call)`

Khởi tạo protothread con (`proto_init` tự động), chạy nó, và chặn cho đến khi nó kết thúc. Khác với `proto_wait_sequence`, **không cần** gọi `proto_init` trước.

- `child_pt`: con trỏ tới `proto_t` của con (ví dụ `&child_ctx.pt`).
- `child_call`: lời gọi hàm con (ví dụ `child_task(&child_ctx)`).

```c
proto_spawn(&ctx->pt, &child_ctx.pt, child_task(&child_ctx));
```

### 4.7. `proto_exit(pt)`

Kết thúc protothread ngay lập tức với trạng thái `EXITED`. Nếu protothread này là con đang được `proto_spawn` hoặc `proto_wait_sequence`, cha sẽ được tiếp tục.

```c
if (!ctx->ack_received) {
    proto_exit(&ctx->pt);
}
```

### 4.8. `proto_restart(pt)`

Khởi tạo lại và chạy lại protothread từ `proto_begin()`. Trả về `WAITING` nên vòng lặp sẽ gọi lại hàm.

```c
proto_restart(&ctx->pt);
```

### 4.9. `proto_end(pt)`

Kết thúc bình thường với trạng thái `ENDED`. Sau khi kết thúc, protothread được tự động reset, có thể dùng lại mà không cần gọi `proto_init`.

---

## 5. Ví dụ

### 5.1. Chờ có phản hồi hoặc hết thời gian

Đã được biên dịch và chạy thử.

```c
#include <stdbool.h>
#include <stdint.h>
#include "proto.h"

typedef struct {
    proto_t pt;
    uint32_t deadline_ms;
    bool ack_received;
} handshake_ctx_t;

static proto_sequence(handshake_run(handshake_ctx_t *ctx, uint32_t now_ms)) {
    proto_begin(&ctx->pt);

    ctx->ack_received = false;
    ctx->deadline_ms = now_ms + 100U;

    proto_wait_until(&ctx->pt, ctx->ack_received || (now_ms >= ctx->deadline_ms));

    if (!ctx->ack_received) {
        proto_exit(&ctx->pt);
    }

    proto_yield(&ctx->pt);

    proto_end(&ctx->pt);
}

int main(void) {
    handshake_ctx_t ctx;
    uint32_t now_ms = 0;

    proto_init(&ctx.pt);

    while (proto_schedule(handshake_run(&ctx, now_ms))) {
        now_ms++;   /* cập nhật tick, xử lý ngắt, đọc phần cứng */
    }

    return 0;
}
```

Lưu ý: `now_ms` được truyền vào mỗi lần gọi, nên hàm luôn thấy giá trị mới nhất.

### 5.2. Chờ một protothread con kết thúc

Đã được biên dịch và chạy thử: con chạy 3 bước, cha chỉ tiếp tục sau khi con kết thúc.

```c
#include <stdio.h>
#include "proto.h"

typedef struct { proto_t pt; int n; } ctx_t;

static proto_sequence(child(ctx_t *c)) {
    proto_begin(&c->pt);
    c->n = 0;
    while (c->n < 3) {
        c->n++;
        proto_yield(&c->pt);
    }
    proto_end(&c->pt);
}

static int parent_done = 0;

static proto_sequence(parent(ctx_t *p, ctx_t *c)) {
    proto_begin(&p->pt);
    proto_init(&c->pt);
    proto_wait_sequence(&p->pt, child(c));
    parent_done = 1;
    proto_end(&p->pt);
}
```

Có thể thay `proto_init` + `proto_wait_sequence` bằng một `proto_spawn(&p->pt, &c->pt, child(c));`.

---

## 6. Quy tắc bắt buộc

### 6.1. Biến cục bộ không được giữ qua điểm dừng

Khi hàm return, stack bị hủy. Biến cục bộ sẽ mất giá trị ở lần gọi sau.

```c
/* SAI */
static proto_sequence(bad(ctx_t *c)) {
    proto_begin(&c->pt);
    int count = 0;              /* count không được khởi tạo lại khi resume */
    proto_yield(&c->pt);
    count++;                    /* giá trị không xác định */
    proto_end(&c->pt);
}

/* ĐÚNG: đặt trạng thái trong struct ngữ cảnh */
typedef struct { proto_t pt; int count; } good_ctx_t;

static proto_sequence(good(good_ctx_t *c)) {
    proto_begin(&c->pt);
    c->count = 0;
    proto_yield(&c->pt);
    c->count++;
    proto_end(&c->pt);
}
```

Biến `static` bên trong hàm cũng là một lựa chọn, nhưng chỉ dùng cho một instance duy nhất.

### 6.2. Mỗi dòng chỉ có một macro `proto_yield*` / `proto_wait*`

Nhãn `case` được sinh từ `__LINE__`. Hai macro cùng dòng sẽ tạo hai nhãn trùng nhau:

```c
proto_yield(&c->pt); proto_yield(&c->pt);   /* lỗi: duplicate case value */
```

Đặt mỗi macro trên một dòng riêng.

### 6.3. Không dùng `switch` lồng bên trong `proto_begin` / `proto_end`

Macro dựa trên `switch` ngoài cùng. Một `switch` khác bên trong sẽ làm các nhãn `case` gắn nhầm vào `switch` đó.

### 6.4. Phải khởi tạo trước khi dùng

- Gọi `proto_init(&ctx->pt)` trước lần đầu chạy.
- Khi hủy một protothread giữa chừng (do sự kiện bên ngoài), gọi lại `proto_init` để reset.

### 6.5. Chỉ dùng macro trong thân hàm protothread

`proto_yield`, `proto_wait_*`, `proto_exit`, `proto_restart`, `proto_spawn` đều `return`. Không được dùng bên trong hàm con thông thường (không phải protothread) hoặc bên trong callback.

### 6.6. Tránh chạy quá nhanh

Khi dùng `proto_yield` hoặc `proto_yield_until` trong vòng `while` của vòng lặp chính, hãy kết hợp với tick hoặc cờ sự kiện. Nếu không, vòng lặp sẽ chạy liên tục và chiếm CPU.

---

## 7. Lưu ý về bộ nhớ

- Mỗi `proto_t` chứa một `jmp_t`, kiểu `unsigned long` trong phiên bản hiện tại. Trên vi điều khiển RAM nhỏ, có thể đổi lại `unsigned short` trong `jmp.h` nếu file hàm không vượt quá 65535 dòng.
- Thư viện không cấp phát bộ nhớ động.

---

## 8. Kiểm tra nhanh khi gặp lỗi

| Triệu chứng | Nguyên nhân thường gặp |
| :--- | :--- |
| `duplicate case value` khi biên dịch | Hai macro `proto_yield*`/`proto_wait*` trên cùng một dòng (mục 6.2). |
| Biến có giá trị rác sau khi resume | Biến cục bộ, hoặc khai báo có khởi tạo sau `proto_begin` (mục 6.1). |
| Protothread không chạy | Quên `proto_init`, hoặc vòng lặp không gọi `proto_schedule`. |
| Vòng lặp không dừng | Điều kiện `wait`/`yield` không bao giờ đúng; hoặc protothread không gọi `proto_end`/`proto_exit`. |
| Protothread con chạy lại từ đầu mỗi lần cha được gọi | Lệnh `proto_init` của con nằm trước `proto_begin` của cha, nên chạy lại mỗi lần lập lịch. Đặt nó sau `proto_begin`. |
| Lỗi link `undefined reference to proto_init` | Quên đưa `proto.c` vào build. |
