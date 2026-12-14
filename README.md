# Meeting Scheduler — Tài liệu bàn giao và hướng dẫn phát triển

> **Mục đích:** Tài liệu này giúp thành viên mới tiếp nhận dự án hiểu kiến trúc, chuẩn bị môi trường, cấu hình cơ sở dữ liệu, biên dịch, khởi chạy, sử dụng tài khoản kiểm thử và xác minh kết nối giữa máy khách và máy chủ.
>
> **Trạng thái tại thời điểm viết tài liệu:** Máy chủ TCP bằng C và máy khách dòng lệnh bằng C đã được triển khai. Hệ thống lưu trữ PostgreSQL và giao thức JSON qua TCP đã hoạt động. Kiểm thử tích hợp TCP đã thành công. Giao diện đồ họa (GUI) **Java Swing** đã được triển khai trong thư mục `gui/` (xem mục 13) và đã kiểm thử thủ công với máy chủ C thật trên macOS (qua Docker). Kiểm thử kết nối giữa hai máy tính vật lý qua mạng LAN **chưa được thực hiện**.

---

## 1. Tổng quan dự án

Meeting Scheduler là ứng dụng theo mô hình máy khách–máy chủ, hỗ trợ giáo viên tạo lịch hẹn và sinh viên đăng ký các khung giờ gặp mặt.

Công nghệ hiện tại:

- **Ngôn ngữ:** C (chuẩn C11) cho máy chủ và máy khách dòng lệnh.
- **Trình biên dịch:** GCC.
- **Giao tiếp mạng:** TCP socket.
- **Giao thức ứng dụng:** JSON, mỗi thông điệp nằm trên một dòng và kết thúc bằng ký tự xuống dòng (newline-delimited JSON).
- **Cơ sở dữ liệu:** PostgreSQL.
- **Thư viện JSON:** cJSON.
- **Xử lý đồng thời phía máy chủ:** pthread.
- **Cổng TCP của máy chủ:** `5000`.

Máy chủ chịu trách nhiệm xử lý nghiệp vụ và truy cập cơ sở dữ liệu. Máy khách gửi yêu cầu đến máy chủ; máy khách không kết nối trực tiếp đến PostgreSQL.

### 1.1. Chức năng theo vai trò

**Sinh viên (Student)**
- Đăng ký và đăng nhập.
- Xem danh sách khung giờ còn khả dụng.
- Đặt lịch.
- Hủy lịch đã đặt.
- Xem lịch theo tuần.
- Đăng xuất.

**Giáo viên (Teacher)**
- Đăng ký và đăng nhập.
- Xem danh sách khung giờ.
- Tạo và chỉnh sửa khung giờ.
- Xem lịch theo ngày, bao gồm các lượt đặt trong từng khung giờ.
- Thêm biên bản/nội dung buổi gặp sau khi buổi gặp đã bắt đầu.
- Xem lịch sử đặt lịch (có áp dụng điều kiện lọc, xem mục 10).
- Đăng xuất.

Máy chủ thực hiện kiểm tra quyền theo vai trò. Việc ẩn một lựa chọn trong menu máy khách không thay thế được việc kiểm tra quyền ở phía máy chủ.

---

## 2. Kiến trúc hệ thống

### 2.1. Kiến trúc logic hiện tại

```text
+----------------------+          TCP / JSON theo dòng          +----------------------+
| Máy khách sinh viên  |  ------------------------------------> |                      |
| client_app           |                                         | Máy chủ TCP viết C   |
+----------------------+                                         | server_app           |
                                                                 |                      |
+----------------------+          TCP / JSON theo dòng          |                      |
| Máy khách giáo viên  |  ------------------------------------> |                      |
| client_app           |                                         +----------+-----------+
+----------------------+                                                    |
                                                                            | SQL
                                                                            v
                                                                 +----------------------+
                                                                 | PostgreSQL           |
                                                                 | meeting_scheduler    |
                                                                 +----------------------+
```

Trong quá trình phát triển, máy khách và máy chủ có thể chạy trên cùng một máy tính nhưng ở hai terminal riêng biệt. Hai chương trình không cần chạy trong cùng một tiến trình.

### 2.2. Mô hình kết nối mạng

- Máy chủ lắng nghe trên cổng TCP `5000`.
- Mã máy chủ hiện tại bind vào địa chỉ `0.0.0.0`, nghĩa là lắng nghe trên tất cả giao diện IPv4 khả dụng trong network namespace của nó.
- Máy khách kết nối đến địa chỉ máy chủ và cổng, sau đó trao đổi JSON theo từng dòng.
- Khi kiểm thử trong cùng môi trường WSL, dùng `127.0.0.1:5000`.
- Windows đã kết nối thành công đến máy chủ WSL qua `127.0.0.1:5000` trong bài kiểm thử PowerShell.
- Chưa kiểm thử kết nối từ một máy tính vật lý thứ hai.

**Lưu ý:** `0.0.0.0` là địa chỉ dùng để bind ở phía máy chủ, không phải địa chỉ mà máy khách nên dùng để kết nối. Máy khách phải dùng IP hoặc hostname có thể truy cập được của máy chủ.

### 2.3. WSL2 và truy cập từ máy khác

Máy chủ phát triển hiện chạy trong Ubuntu trên WSL2. Kiểm thử Windows kết nối đến WSL qua localhost đã thành công:

```powershell
Test-NetConnection -ComputerName localhost -Port 5000
```

Kết quả:

```text
TcpTestSucceeded : True
```

Một đoạn mã PowerShell dùng `TcpClient` cũng đã gửi thành công yêu cầu đăng nhập JSON và nhận phản hồi JSON hợp lệ từ máy chủ C.

Điều này xác nhận giao tiếp giữa Windows host và WSL trên cùng laptop, **không đồng nghĩa** máy tính khác đã truy cập được máy chủ WSL.

Khi cần kiểm thử hai máy qua mạng LAN:

1. Kết nối cả hai máy vào cùng Wi-Fi/router, hoặc bảo đảm chúng có định tuyến mạng đến nhau.
2. Giữ máy chủ và PostgreSQL chạy trên máy chủ.
3. Lấy địa chỉ IPv4 LAN của Windows bằng lệnh `ipconfig`.
4. Lấy địa chỉ IPv4 của WSL bằng lệnh `hostname -I`.
5. Nếu chế độ mạng WSL hiện tại yêu cầu, cấu hình Windows port forwarding từ TCP `5000` trên Windows sang TCP `5000` trên IP WSL.
6. Tạo quy tắc Windows Firewall chỉ cho phép TCP `5000`, ưu tiên giới hạn trong mạng Private.
7. Cấu hình máy khách ở máy thứ hai kết nối đến IP LAN của Windows và cổng `5000`.
8. Kiểm tra cổng TCP trước, sau đó kiểm tra bằng yêu cầu LOGIN thực tế.

Không mở trực tiếp cổng TCP `5000` ra Internet công cộng. Không mở cổng PostgreSQL cho máy khách hoặc Internet. Nếu cần truy cập từ các mạng khác nhau, hãy sử dụng VPN được bảo mật hoặc triển khai máy chủ lên môi trường hosting phù hợp.

Ví dụ lệnh `portproxy` trên Windows (không chạy trước khi đã xác định đúng IP Windows và WSL):

```powershell
# Mở PowerShell bằng quyền Administrator.
# Thay <WSL_IP> bằng địa chỉ IPv4 hiện tại của WSL.
netsh interface portproxy add v4tov4 `
  listenaddress=0.0.0.0 listenport=5000 `
  connectaddress=<WSL_IP> connectport=5000
```

IP WSL có thể thay đổi sau khi khởi động lại WSL, vì vậy có thể cần cập nhật quy tắc chuyển tiếp. Đồng thời cần có quy tắc Firewall tương ứng. Xóa quy tắc chuyển tiếp khi không còn sử dụng:

```powershell
netsh interface portproxy delete v4tov4 `
  listenaddress=0.0.0.0 listenport=5000
```

Quy trình LAN cụ thể cần được kiểm chứng trên cấu hình Windows/WSL thực tế trước khi xem là quy trình triển khai chính thức.

---

## 3. Cấu trúc mã nguồn

Các tệp đã biết trong dự án gồm:

```text
meeting-scheduler/
├── Makefile
├── server/
│   ├── main.c
│   └── handlers_*.c
├── client/
│   ├── main.c
│   ├── net.c
│   └── net.h
├── common/
│   ├── framing.c
│   ├── framing.h
│   ├── protocol.h
│   ├── protocol_json.c
│   └── protocol_json.h
├── src/
│   └── services.c
├── tests/
│   └── integration_tcp.py
└── ...
```

Đây là sơ đồ một số tệp nguồn đã biết, không thay thế việc kiểm tra toàn bộ repository. Có thể liệt kê các tệp thực tế bằng:

```bash
cd ~/meeting-scheduler
find . -maxdepth 3 -type f | sort
```

Ghi chú:

- `server/main.c` là điểm bắt đầu hiện tại của máy chủ.
- `client/main.c` là điểm bắt đầu hiện tại của máy khách dòng lệnh.
- `client/net.c` và `client/net.h` triển khai kết nối TCP và gửi/nhận yêu cầu của máy khách.
- `common/framing.c/.h` xử lý phân khung thông điệp theo newline.
- `common/protocol_json.c/.h` xử lý phân tích cú pháp và tuần tự hóa giao thức JSON.
- `src/services.c` chứa logic nghiệp vụ, bao gồm điều kiện lọc lịch sử của giáo viên.
- `server.c` và `client.c` ở thư mục gốc là các bản thử nghiệm cũ. Không mặc định đây là các tệp được Makefile sử dụng; hãy dùng đúng target trong Makefile.

Thư mục `gui/` chứa giao diện đồ họa **Java Swing** (không dùng thư viện ngoài, chỉ cần JDK). Chi tiết cấu trúc, cách build, chạy và test xem mục 13.

---

## 4. Môi trường phát triển

Môi trường đã sử dụng:

- Laptop Windows.
- WSL2 với Ubuntu 22.04.
- Đường dẫn dự án trong Ubuntu: `~/meeting-scheduler`.
- Python 3.10.12 có sẵn trong WSL (dùng để chạy integration test).
- GCC hỗ trợ C11.
- PostgreSQL.
- Header và thư viện phát triển cJSON.
- pthread từ bộ công cụ Linux tiêu chuẩn.

### 4.1. Kiểm tra công cụ

Trong terminal Ubuntu WSL:

```bash
gcc --version
make --version
python3 --version
psql --version
```

Kiểm tra header cJSON:

```bash
test -f /usr/include/cjson/cJSON.h && echo "Đã tìm thấy header cJSON"
```

Nếu thiếu các gói phụ thuộc trên Ubuntu, có thể cài bằng:

```bash
sudo apt update
sudo apt install -y build-essential make gcc gdb pkg-config \
  libcjson-dev postgresql postgresql-client python3
```

GUI Java Swing cần JDK (OpenJDK 17 trở lên; đã kiểm thử với OpenJDK 23). JDK không bắt buộc để biên dịch hoặc chạy máy khách/máy chủ C. Cài trên Ubuntu bằng `sudo apt install -y openjdk-17-jdk`, hoặc trên macOS bằng `brew install openjdk`.

### 4.2. Vị trí repository

Thư mục dự án trong môi trường phát triển:

```bash
~/meeting-scheduler
```

Bắt đầu làm việc bằng:

```bash
cd ~/meeting-scheduler
```

---

## 5. Cấu hình cơ sở dữ liệu

Thông số kết nối database đã dùng trong quá trình phát triển:

| Thuộc tính | Giá trị môi trường phát triển |
|---|---|
| Host | `127.0.0.1` |
| Port | `5433` |
| Database | `meeting_scheduler` |
| Database user | `meeting_app` |
| Nguồn mật khẩu | Biến môi trường `MEETING_DB_PASSWORD` |
| Mật khẩu phát triển đã dùng khi test | `123456` |

Máy chủ đọc mật khẩu database từ biến môi trường:

```bash
export MEETING_DB_PASSWORD=123456
```

**Cảnh báo:** `123456` là mật khẩu yếu chỉ dùng cho database phát triển cục bộ. Không dùng lại trong production, không commit vào source control và không công khai trong repository. Khi triển khai thật, hãy dùng secret mạnh và tài khoản PostgreSQL có quyền tối thiểu cần thiết.

Cổng PostgreSQL được cấu hình trong dự án là `5433`. Không mặc định PostgreSQL đang chạy ở cổng Ubuntu phổ biến `5432`.

Nếu database đã được khởi tạo bằng schema cũ, chạy lệnh sau với tài khoản quản trị schema (đặt `MEETING_SCHEMA_OWNER` bằng tên tài khoản đó) trước khi dùng server mới. Lệnh chỉ thêm hai cột cho giờ hẹn tại thời điểm hủy. Database mới dùng `sql/schema.sql` như bình thường.

```bash
psql -h 127.0.0.1 -p 5433 -U "$MEETING_SCHEMA_OWNER" -d meeting_scheduler \
  -v ON_ERROR_STOP=1 -f sql/add_cancellation_slot_times.sql
```

### 5.1. Kiểm tra PostgreSQL

Cấu hình service/cluster PostgreSQL có thể khác nhau giữa các máy. Kiểm tra bằng:

```bash
pg_lsclusters
```

Kiểm tra cổng đang lắng nghe:

```bash
ss -lntp | grep ':5433'
```

Thử kết nối (có thể được yêu cầu nhập mật khẩu):

```bash
PGPASSWORD=123456 psql \
  -h 127.0.0.1 -p 5433 \
  -U meeting_app -d meeting_scheduler \
  -c '\conninfo'
```

Nếu lệnh thất bại trên máy mới, có thể cần tạo database, role, schema và dữ liệu mẫu từ các tệp SQL/setup của dự án. Hãy tìm các tệp liên quan trước:

```bash
find . -maxdepth 4 -type f \( -iname '*.sql' -o -iname '*schema*' -o -iname '*seed*' \) -print
```

**Lệnh khởi tạo schema/migration chính xác chưa được ghi nhận trong tài liệu bàn giao này.** Không tự đoán hoặc chạy SQL tùy ý. Hãy kiểm tra các tệp SQL và script trong repository, xác minh quy trình rồi cập nhật tài liệu.

---

## 6. Biên dịch chương trình

Thực hiện từ thư mục gốc dự án.

### 6.1. Biên dịch máy chủ dùng PostgreSQL

```bash
cd ~/meeting-scheduler
make server BACKEND=postgres
```

Tệp thực thi được tạo:

```text
server_app
```

### 6.2. Biên dịch máy khách dòng lệnh

```bash
cd ~/meeting-scheduler
make client
```

Tệp thực thi được tạo:

```text
client_app
```

### 6.3. Xóa các tệp build

```bash
make clean
```

`make clean` xóa các tệp thực thi được tạo như `main`, `server_app`, `client_app`. Sau đó cần biên dịch lại bằng các lệnh tương ứng.

### 6.4. Quy trình clean build khuyến nghị

```bash
cd ~/meeting-scheduler
make clean
make server BACKEND=postgres
make client
```

Cần xử lý các cảnh báo/lỗi biên dịch trước khi tiếp tục. Mã máy khách sử dụng macro POSIX feature-test cho các hàm như `localtime_r`; giữ macro ở đầu tệp nguồn liên quan.

---

## 7. Khởi chạy máy chủ và máy khách

### 7.1. Khởi động PostgreSQL trước

Đảm bảo PostgreSQL được cấu hình ở cổng `5433` đang chạy và có thể kết nối đến database.

### 7.2. Khởi động máy chủ

Mở terminal WSL thứ nhất:

```bash
cd ~/meeting-scheduler
export MEETING_DB_PASSWORD=123456
./server_app
```

Giữ tiến trình này chạy trong khi sử dụng máy khách. Máy chủ lắng nghe trên TCP port `5000`.

Mở terminal WSL khác để kiểm tra socket:

```bash
ss -lntp | grep ':5000'
```

Địa chỉ lắng nghe mong đợi trong phiên bản hiện tại tương tự:

```text
0.0.0.0:5000
```

### 7.3. Khởi động máy khách dòng lệnh

Mở terminal WSL thứ hai:

```bash
cd ~/meeting-scheduler
./client_app
```

Máy khách kết nối đến endpoint máy chủ đã cấu hình. Trong môi trường phát triển hiện tại, endpoint là `127.0.0.1:5000`.

Nếu máy khách chạy trên một máy tính khác, endpoint phải được đổi/cấu hình thành IP máy chủ có thể truy cập và cổng tương ứng. Không dùng `127.0.0.1` để trỏ đến máy chủ từ máy khách từ xa: địa chỉ này luôn trỏ về chính máy đang chạy máy khách.

---

## 8. Tài khoản phát triển và kiểm thử

Các tài khoản sau đã được sử dụng trong quá trình phát triển và có thể đang tồn tại trong database hiện tại. Đây là **tài khoản kiểm thử**, không phải tài khoản production.

| Vai trò | Username | Password | Ghi chú |
|---|---|---|---|
| Giáo viên | `teacher01` | `123456` | Tài khoản phát triển có sẵn |
| Sinh viên | `testuser01` | `123456` | Tài khoản phát triển có sẵn |
| Giáo viên | `teacher02` | `123456` | Tài khoản phát triển có sẵn |
| Giáo viên | `teacher001` | `abcdef` | Dùng cho kiểm thử slot/teacher |
| Sinh viên | `student001` | `abcdef` | Dùng cho kiểm thử đặt lịch |

Thông tin hồ sơ đã xác nhận trong quá trình test:

- `teacher001`: giáo viên, tên hiển thị `Le Van B`, user ID `10`.
- `student001`: sinh viên, tên hiển thị `Tran Van C`, user ID `11`.
- `student001` đã đặt thành công slot ID `8`, tạo booking ID `10` trong database phát triển.

Lưu ý về tài khoản và session:

- Máy chủ từ chối lần LOGIN thứ hai của `teacher001` khi tài khoản đang có phiên đăng nhập hoạt động, trả code `410` và thông báo `Account is already logged in`.
- Hãy đăng xuất từ client đang giữ phiên trước khi đăng nhập lại cùng tài khoản, hoặc dùng tài khoản test khác.
- Các tài khoản và ID này mô tả database phát triển tại thời điểm kiểm thử. Database mới có thể không chứa chúng.
- Không công khai thông tin đăng nhập người dùng thật. Hãy thay thế hoặc xóa mật khẩu test trước khi triển khai công khai/production.

---

## 9. Giao thức JSON qua TCP

### 9.1. Cơ chế phân khung thông điệp

Giao thức sử dụng JSON phân tách bằng newline:

- Mỗi dòng chứa một JSON request.
- Dữ liệu được mã hóa UTF-8.
- Ký tự newline (`\n`) kết thúc request.
- Máy chủ gửi một JSON response kết thúc bằng newline.
- Máy khách phải đọc đủ một dòng hoàn chỉnh; một lần đọc TCP không đảm bảo trả về toàn bộ JSON message.

Ví dụ request:

```json
{"type":"LOGIN","req_id":1,"data":{"username":"student001","password":"abcdef"}}
```

Ví dụ response thành công:

```json
{"type":"LOGIN","req_id":1,"code":200,"data":{"user_id":11,"username":"student001","name":"Tran Van C","role":"student"}}
```

Ví dụ response lỗi:

```json
{"type":"LOGIN","req_id":1,"code":410,"data":{"msg":"Account is already logged in"}}
```

Các trường response:

- `type`: tên command.
- `req_id`: mã request được server trả lại.
- `code`: mã kết quả của protocol/ứng dụng.
- `data`: dữ liệu phản hồi. Với response lỗi, trường `data` chứa `msg` mô tả lỗi.

Không mong đợi trường `status`. Định dạng response hiện tại dùng `code` và `data`.

### 9.2. Danh sách command

Máy chủ hiện triển khai 13 command:

| Command | Vai trò/mục đích | Dữ liệu request chính |
|---|---|---|
| `REGISTER` | Tạo tài khoản | `username`, `password`, `name`, `role` |
| `LOGIN` | Đăng nhập | `username`, `password` |
| `LOGOUT` | Đăng xuất | `{}` |
| `LIST_SLOTS` | Liệt kê khung giờ khả dụng | `{}` |
| `BOOK` | Đặt khung giờ | `slot_id`, `mode` |
| `CANCEL` | Hủy lượt đặt | `booking_id` |
| `VIEW_WEEK` | Lịch tuần của sinh viên | `start_time`, `end_time` |
| `CREATE_SLOT` | Giáo viên tạo khung giờ | `start_time`, `end_time`, `max_size`, `type` |
| `EDIT_SLOT` | Giáo viên sửa khung giờ | `slot_id`, `start_time`, `end_time`, `max_size`, `type` |
| `VIEW_DAY` | Lịch ngày của giáo viên | `start_time`, `end_time` |
| `ADD_MINUTES` | Giáo viên thêm nội dung buổi gặp | `booking_id`, `content` |
| `HISTORY` | Lịch sử đặt lịch của giáo viên | `{}` |
| `LIST_CANCELLATIONS` | Danh sách lượt hủy thuộc khung giờ của giáo viên đang đăng nhập | `{}` |

Máy chủ kiểm tra quyền theo vai trò. Tổng quát:

- Sinh viên: `LIST_SLOTS`, `BOOK`, `CANCEL`, `VIEW_WEEK`.
- Giáo viên: `LIST_SLOTS`, `CREATE_SLOT`, `EDIT_SLOT`, `VIEW_DAY`, `ADD_MINUTES`, `HISTORY`, `LIST_CANCELLATIONS`.
- `REGISTER`, `LOGIN`, `LOGOUT` là các thao tác đăng ký/xác thực/session.

### 9.3. Cách biểu diễn thời gian

Protocol/service sử dụng Unix timestamp (giây) cho các giá trị thời gian như `start_time` và `end_time`. Máy khách dòng lệnh nhận thời gian ở dạng ngày/giờ dễ đọc rồi chuyển thành timestamp.

Khi tự tạo request để test, cần bảo đảm timestamp tương ứng với ngày và múi giờ dự định. Không trộn lẫn chuỗi giờ địa phương, timestamp UTC và Unix timestamp.

---

## 10. Các quy tắc nghiệp vụ quan trọng đã quan sát

- Một slot có loại như individual hoặc group và giới hạn số người (`max_size`).
- Một booking có chế độ như individual hoặc group.
- Máy chủ theo dõi số booking còn hiệu lực và trạng thái khóa chế độ của slot.
- Giáo viên có thể xem lịch theo ngày và thấy các booking còn hiệu lực nằm bên trong từng slot.
- `ADD_MINUTES` bị từ chối với thông báo `Meeting has not started` nếu thời gian bắt đầu buổi gặp nằm trong tương lai. Đây là hành vi nghiệp vụ dự kiến, không phải lỗi mạng.
- `HISTORY` loại các booking không còn hiệu lực và các buổi gặp trong tương lai. Vì vậy booking tương lai chưa xuất hiện trong lịch sử giáo viên trước khi buổi gặp bắt đầu.
- `VIEW_DAY` có thể hiển thị slot tương lai và booking thuộc slot đó; đây là màn hình phù hợp để kiểm tra một booking tương lai.
- Việc kiểm tra quyền và dữ liệu ở server luôn là nguồn quyết định cuối cùng.

---

## 11. Kiểm thử

### 11.1. Kiểm thử tích hợp TCP

Từ thư mục gốc dự án:

```bash
cd ~/meeting-scheduler
python3 tests/integration_tcp.py
```

Bài test đã chạy thành công trong quá trình phát triển và báo:

```text
ALL TCP INTEGRATION TESTS PASSED
```

Bài test bao phủ luồng tích hợp TCP và cả 12 command phía server, bao gồm xác thực/session và phân quyền.

Chạy lại sau khi thay đổi protocol, handler, service, thao tác database hoặc networking.

Bài test có thể tạo dữ liệu trong database. Chỉ chạy với database phát triển/kiểm thử, không chạy trên dữ liệu production.

### 11.2. Kiểm thử thủ công bằng terminal client

Luồng kiểm thử gợi ý:

1. Khởi động PostgreSQL và `server_app`.
2. Chạy `client_app`.
3. Đăng nhập bằng tài khoản giáo viên.
4. Tạo một slot trong tương lai.
5. Đăng xuất.
6. Đăng nhập bằng tài khoản sinh viên.
7. Xem slot và đặt lịch.
8. Đăng xuất.
9. Đăng nhập lại bằng tài khoản giáo viên.
10. Mở lịch ngày chứa slot và xác nhận booking của sinh viên xuất hiện.

Trong quá trình phát triển, `student001` đã đặt slot `8` (booking `10`) và giáo viên `teacher001` nhìn thấy booking này trong `VIEW_DAY`, với `active_count: 1`.

### 11.3. Kiểm tra protocol từ Windows PowerShell

PowerShell trên Windows đã kết nối thành công đến server WSL bằng `TcpClient`, gửi request LOGIN JSON có newline và nhận response JSON hợp lệ.

Ví dụ:

```powershell
$client = [System.Net.Sockets.TcpClient]::new()
$client.Connect("127.0.0.1", 5000)
$stream = $client.GetStream()

$request = '{"type":"LOGIN","req_id":2,"data":{"username":"student001","password":"abcdef"}}' + "`n"
$bytes = [System.Text.Encoding]::UTF8.GetBytes($request)
$stream.Write($bytes, 0, $bytes.Length)

$response = ""
while ($true) {
    $b = $stream.ReadByte()
    if ($b -eq -1 -or $b -eq 10) { break }
    $response += [char]$b
}
$response

$client.Close()
```

Response thành công đã nhận được:

```json
{"type":"LOGIN","req_id":2,"code":200,"data":{"user_id":11,"username":"student001","name":"Tran Van C","role":"student"}}
```

Đoạn PowerShell này chỉ kiểm tra protocol, không chạy `client_app`.

### 11.4. Những phần kiểm thử còn thiếu

- Chưa có máy tính vật lý thứ hai kết nối qua Wi-Fi/LAN.
- GUI Java Swing đã được kiểm thử thủ công trên macOS với máy chủ C thật (Docker, `BACKEND=memory`); chưa kiểm thử với PostgreSQL và chưa kiểm thử qua mạng LAN giữa hai máy vật lý.
- Chưa thực hiện thành công thao tác `ADD_MINUTES` thủ công với một buổi gặp đã đến thời gian bắt đầu trong phiên terminal tương tác. Integration test đã kiểm tra command phía server; trường hợp slot tương lai bị từ chối đã được xác nhận là đúng.
- Quy trình khởi tạo database trên máy hoàn toàn mới cần được xác minh từ các tệp SQL/setup của repository.

---

## 12. Xử lý sự cố thường gặp

### Máy chủ không kết nối được PostgreSQL

Kiểm tra:

```bash
echo "$MEETING_DB_PASSWORD"
ss -lntp | grep ':5433'
pg_lsclusters
```

Xác minh host, port, database, role, password và việc khởi tạo database. Khởi động server trong cùng terminal đã export `MEETING_DB_PASSWORD`.

### Máy khách không kết nối được máy chủ

Kiểm tra server đang chạy:

```bash
ss -lntp | grep ':5000'
```

Với máy khách trong cùng môi trường WSL, dùng `127.0.0.1:5000`.

Với Windows host, kiểm tra:

```powershell
Test-NetConnection -ComputerName localhost -Port 5000
```

Với máy tính từ xa, không dùng `127.0.0.1`; hãy dùng IP máy chủ có thể truy cập và kiểm tra định tuyến, port forwarding, Firewall.

### Lỗi `Account is already logged in`

Tài khoản đang có session hoạt động theo trạng thái server. Hãy đăng xuất từ client đang giữ session hoặc dùng tài khoản test khác. Nếu đóng client mà không đăng xuất, session có thể còn tồn tại tùy cơ chế quản lý session của server.

### Lỗi `Meeting has not started`

Đây là phản hồi nghiệp vụ của `ADD_MINUTES` khi thời gian bắt đầu buổi gặp còn ở tương lai. Không phải lỗi TCP hoặc JSON.

### Chạy `gui/run_server_docker.sh` báo `port is already allocated` / `address already in use`

Trên macOS, cổng `5000` thường bị **AirPlay Receiver** chiếm. Script tự động chuyển sang cổng `5001` trên máy host (server C trong container vẫn chạy cổng `5000`). Khi đó chạy GUI bằng `./gui/run_gui.sh 127.0.0.1 5001`.

Nếu container cũ còn sót, dừng bằng:

```bash
docker rm -f meeting-scheduler-server
```

### `make clean` đã xóa executable

Đây là hành vi bình thường. Biên dịch lại:

```bash
make server BACKEND=postgres
make client
```

---

## 13. Giao diện đồ họa (GUI) Java Swing

GUI là một chương trình máy khách độc lập viết bằng **Java Swing** (không dùng thư viện ngoài, chỉ cần JDK), nằm trong thư mục `gui/`. GUI dùng cùng giao thức TCP/JSON theo dòng như `client_app`, nên không cần sửa máy chủ C và không kết nối trực tiếp đến PostgreSQL. Chạy được trên macOS, Linux và Windows.

### 13.1. Cấu trúc thư mục `gui/`

```text
gui/
├── src/
│   ├── Main.java           # Điểm vào: java Main [host] [port]
│   ├── JsonUtil.java       # Parser/serializer JSON (không phụ thuộc thư viện ngoài)
│   ├── Protocol.java       # Hằng số, mã lỗi (khớp common/protocol.h), đổi timestamp <-> ngày giờ
│   ├── NetworkClient.java  # Socket TCP, phân khung theo '\n', đối chiếu req_id
│   ├── UiStyle.java        # Giao diện dùng chung (màu, font, bảng)
│   ├── LoginFrame.java     # Nhập host/port, Login, Register, rẽ nhánh theo vai trò
│   ├── StudentFrame.java   # Giao diện sinh viên
│   └── TeacherFrame.java   # Giao diện giáo viên
├── run_gui.sh              # Biên dịch và chạy GUI
├── run_server_docker.sh    # Chạy máy chủ C thật trong Docker (BACKEND=memory)
└── mock_server.py          # Máy chủ giả lập bằng Python để phát triển nhanh
```

### 13.2. Chức năng

**Sinh viên:** xem khung giờ còn trống (có lọc theo giáo viên và loại slot), đặt lịch cá nhân hoặc nhóm, xem lịch theo tuần, hủy lịch.

**Giáo viên:** khai báo khung giờ (`individual`, `group`, `both`), sửa khung giờ, xem lịch theo ngày kèm danh sách sinh viên đã đặt, nhập hoặc sửa biên bản họp (cho buổi đang diễn ra hoặc đã qua), xem lịch sử các buổi họp (có bộ lọc theo từng sinh viên ở phía GUI).

**Thông báo hủy lịch:** tab **Booking Cancellations** của giáo viên tải danh sách khi đăng nhập và làm mới mỗi 5 giây. Lượt hủy mới trong phiên hiện banner có nút **View** và tự ẩn sau 6 giây. Danh sách giữ giờ hẹn tại thời điểm hủy kể cả khi khung giờ được sửa sau đó.

Mọi thao tác mạng chạy trong `SwingWorker` nên giao diện không bị treo khi chờ máy chủ. Thời gian được đổi giữa Unix timestamp (gửi/nhận với máy chủ) và `YYYY-MM-DD HH:MM` theo múi giờ máy khách.

### 13.3. Biên dịch và chạy

Yêu cầu: JDK 17 trở lên (`javac -version`).

```bash
./gui/run_gui.sh                  # kết nối mặc định 127.0.0.1:5000
./gui/run_gui.sh 192.168.1.10 5000
./gui/run_gui.sh --jar            # đóng gói gui/build/meeting-gui.jar
java -jar gui/build/meeting-gui.jar <host> <port>
```

Host và port cũng có thể nhập trực tiếp trên màn hình đăng nhập (nút `Test` để thử kết nối).

### 13.4. Kiểm thử GUI trên macOS (máy chủ C không chạy native được)

`src/password.c` dùng `<crypt.h>`/`crypt_r()` của Linux nên máy chủ C không biên dịch trực tiếp trên macOS. Có hai cách:

**Cách 1 — Máy chủ C thật trong Docker (khuyến nghị):**

```bash
./gui/run_server_docker.sh        # build và chạy server_app với BACKEND=memory
./gui/run_gui.sh 127.0.0.1 5001   # dùng cổng script in ra
```

- Script dùng Ubuntu 22.04, không cần cài PostgreSQL; dữ liệu nằm trong RAM và mất khi dừng container, nên cần tự đăng ký tài khoản mới.
- Trên macOS, cổng `5000` thường bị AirPlay Receiver chiếm; script tự map sang cổng host `5001`. Có thể chỉ định cổng: `./gui/run_server_docker.sh 5002`.
- Dừng bằng `Ctrl+C`, hoặc `docker rm -f meeting-scheduler-server`.

**Cách 2 — Máy chủ giả lập bằng Python (phát triển giao diện nhanh):**

```bash
python3 gui/mock_server.py        # cổng 5000, có thể truyền cổng khác: python3 gui/mock_server.py 5099
./gui/run_gui.sh
```

Có sẵn tài khoản `teacher01`, `student01`, `student02` (mật khẩu `123456`) và dữ liệu mẫu. `mock_server.py` chỉ mô phỏng giao thức để phát triển GUI; kiểm tra cuối cùng phải dùng máy chủ C thật.

### 13.5. Lưu ý

- Mã lỗi, tên command (`REGISTER`, `LOGIN`, `CREATE_SLOT`...) và định dạng thời gian của GUI phải khớp `common/protocol.h` và `server/dispatcher.c`. Khi đổi giao thức phía máy chủ, cần cập nhật `gui/src/Protocol.java` và các màn hình tương ứng.
- Lệnh `HISTORY` hiện chưa nhận tham số sinh viên; GUI lọc theo sinh viên ở phía máy khách trên toàn bộ kết quả trả về.
- Yêu cầu đề tài ghi máy khách và máy chủ chạy trên hai máy riêng; cần kiểm thử GUI qua LAN trước khi báo cáo.

---

## 14. Danh sách việc cần làm trước khi triển khai thực tế

Dự án hiện tại là hệ thống phát triển/demo, chưa sẵn sàng để mở trực tiếp ra Internet công cộng.

Trước khi triển khai thực tế:

- [ ] Chuyển server khỏi laptop/WSL của lập trình viên sang máy chủ luôn hoạt động hoặc VPS.
- [ ] Cấu hình hostname/IP ổn định và phương thức truy cập mạng an toàn.
- [ ] Bổ sung TLS để mã hóa lưu lượng client-server.
- [ ] Lưu mật khẩu dưới dạng hash bằng thuật toán phù hợp; tuyệt đối không lưu mật khẩu dạng plaintext.
- [ ] Thay toàn bộ tài khoản test và secret database phát triển.
- [ ] Dùng tài khoản PostgreSQL có quyền tối thiểu.
- [ ] Giữ PostgreSQL ở mạng riêng; không mở cổng database cho client.
- [ ] Bổ sung session expiration và xử lý dọn session khi client ngắt kết nối.
- [ ] Giới hạn kích thước request, tốc độ request và kiểm tra dữ liệu đầu vào.
- [ ] Cấu hình log nhưng không ghi mật khẩu hoặc dữ liệu nhạy cảm.
- [ ] Thiết lập backup database và quy trình khôi phục.
- [ ] Thiết lập cơ chế giám sát/tự khởi động lại server khi lỗi.
- [ ] Kiểm thử nhiều client đồng thời và các tình huống mất kết nối/kết nối lại.
- [ ] Xác minh Firewall và cấu hình triển khai.
- [ ] Tài liệu hóa việc khởi tạo schema/migration database.

---

## 15. Checklist nhanh cho thành viên mới

1. Cài WSL2 Ubuntu 22.04 (hoặc chuẩn bị môi trường Linux tương thích).
2. Nhận source code và kiểm tra các tệp thực tế trong repository.
3. Cài GCC, Make, cJSON, PostgreSQL và Python 3.
4. Tìm hiểu các tệp schema/setup database.
5. Tạo/cấu hình PostgreSQL database `meeting_scheduler` và role `meeting_app` trên port `5433`.
6. Export `MEETING_DB_PASSWORD` trong terminal chạy server.
7. Biên dịch bằng `make server BACKEND=postgres` và `make client`.
8. Khởi động PostgreSQL.
9. Chạy `./server_app`.
10. Mở terminal khác và chạy `./client_app`.
11. Chạy `python3 tests/integration_tcp.py`.
12. Chỉ sử dụng tài khoản test trong database phát triển cục bộ.
13. Đọc phần mạng và bảo mật trước khi thử kết nối LAN hoặc Internet.
14. Thử GUI: cài JDK, chạy `./gui/run_gui.sh <host> <port>` (xem mục 13).

---

## 16. Thông tin đã xác nhận và thông tin cần kiểm tra thêm

Tài liệu này phân biệt rõ thông tin đã quan sát được với các mục chưa xác minh.

**Đã xác nhận trong quá trình phát triển**
- Môi trường WSL Ubuntu 22.04 và Python 3.10.12.
- Target build server: `make server BACKEND=postgres`.
- Target build client: `make client`.
- TCP port `5000`; server lắng nghe trên `0.0.0.0:5000`.
- Cấu hình database đã dùng: host `127.0.0.1`, port `5433`, database `meeting_scheduler`, user `meeting_app`.
- Mật khẩu server đọc từ biến môi trường `MEETING_DB_PASSWORD`.
- Header cJSON nằm dưới `/usr/include/cjson/`.
- TCP integration test đã thành công.
- PowerShell trên Windows kết nối được đến WSL localhost và gửi request LOGIN JSON thành công.
- Luồng sinh viên đặt lịch và giáo viên xem booking trong `VIEW_DAY` đã được kiểm tra thủ công.

**Thành viên tiếp nhận cần xác minh**
- Cách cài PostgreSQL/cluster và lệnh khởi tạo schema chính xác trên máy mới.
- Tên và thứ tự chạy các tệp SQL migration/seed.
- Makefile/máy khách hiện tại có hỗ trợ cấu hình endpoint mà không sửa source hay không.
- Kết nối LAN từ máy tính vật lý thứ hai.
- Kiểm thử GUI Java Swing với máy chủ dùng PostgreSQL và qua mạng LAN giữa hai máy vật lý.
- Cấu hình bảo mật và triển khai production.

Khi xác minh được mục nào, hãy cập nhật tài liệu bằng câu lệnh chính xác và output mong đợi.
