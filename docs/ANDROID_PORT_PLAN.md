# Kế hoạch phát triển bản Android

## Hiện trạng

- Bản APK ARM64 chạy engine C++17 gốc trên SDL2 và hỗ trợ điều khiển cảm ứng tiếng Việt có dấu.
- Chế độ RTS độc lập có năm nhiệm vụ nguyên bản với kinh tế, xây dựng, huấn luyện, nghiên cứu, AI và lưu trận. Thư viện dữ liệu cổ điển hỗ trợ nhập và kiểm tra tệp tại chỗ từ bản game của người dùng.
- Đấu tùy chọn tạo 1.000 bố cục 48×32 đối xứng từ mã 000–999. Tài nguyên khởi đầu cân bằng, hai lối vượt luôn thông và trận kết thúc khi một căn cứ bị phá. Mã được lưu trong bản lưu v13 của chế độ này. Năm màn chiến dịch dùng bản lưu v12 và hồ sơ thành tích riêng.
- Đường đi giữ lưới bốn hướng để tương thích dữ liệu lưu trận. A* tìm ô đích gần nhất trong các vị trí hợp lệ, dùng thứ tự ứng viên khi hai đường dài bằng nhau. Đội hình gọn và tuần tra xét từng vòng quanh đích. Quân tầm xa có thể chọn lại vị trí bắn khi đường tiếp cận bị chặn.
- Hàng đợi điểm đến dùng chung cho di chuyển và vừa đi vừa đánh. Chặng nối được kiểm tra từ đích dự kiến, rồi tìm đường lại từ vị trí thực khi bắt đầu. Bản lưu v12 giữ các điểm chờ và tải được các bản v1–v11.
- Hộ tống cho quân chiến đấu bám mục tiêu đồng minh qua các ô tiếp cận thông nhau, nhường bước kế tiếp của mục tiêu và đánh đơn vị địch trong tầm. Bản lưu v15 giữ tham chiếu mục tiêu.
- Lệnh tấn công trực tiếp dùng chung tầm nhìn với bản đồ. Khi mất dấu, quân tiến về vị trí đã thấy cho tới khi quan sát được ô đó hoặc thấy lại mục tiêu. Bản lưu v16 giữ ô cuối đã thấy; các trận không có lệnh này vẫn dùng phiên bản lưu phù hợp trước đó.
- Quân cận chiến chọn ô tiếp cận theo khoảng cách thực tới mục tiêu khi mục tiêu đứng giữa hai ô.
- Căn cứ có thể tập kết công nhân mới vào nguồn tài nguyên đang thấy. Engine chọn lối ra có đường ngắn nhất tới nguồn và dùng lệnh thu thập thông thường. Bản lưu v14 giữ tham chiếu nguồn. Trận không có cờ tài nguyên tiếp tục lưu theo v12 hoặc v13.
- Engine kiểm tra khoảng cách với quân khác trên toàn bộ đoạn di chuyển mỗi nhịp. Các đơn vị chồng nhau trong bản lưu cũ vẫn có thể tách ra.

## Nguồn mở và đóng gói

- Giữ SDL2 ở commit được ghim trong submodule và giữ thông báo giấy phép. Công cụ xuất DAT trên máy phát triển dùng GenieUtils ở commit được ghim trong workflow kiểm thử DAT.
- Gói cài đặt chỉ chứa APK và hướng dẫn. Tệp nhập từ Age of Empires và Rise of Rome nằm trong vùng riêng của ứng dụng.
- Workflow ARM64 dùng keystore cố định cho build push. Bản kiểm tra pull request có quy trình ký debug riêng.

## Phạm vi còn lại

1. Kiểm tra từng định dạng dữ liệu cổ điển với bản hợp pháp của người dùng, nhất là khác biệt giữa Age of Empires và Rise of Rome.
2. Mở rộng engine RTS nguyên bản với bản đồ, kinh tế, hành vi quân và AI gần với trải nghiệm RTS trên PC.
3. Đo thời gian khung hình, kiểm tra cảm ứng và thử cập nhật APK trên điện thoại ARM64 thật sau khi build đã qua hồi quy.
