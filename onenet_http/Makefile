# OneNet HTTP 温度数据上传程序 Makefile

CC = gcc
CFLAGS = -Wall -Wextra -O2
LDFLAGS = -lcurl

TARGET = onenet_http_upload
SRC = onenet_http_upload.c

.PHONY: all clean run

all: $(TARGET)

$(TARGET): $(SRC)
	$(CC) $(CFLAGS) -o $@ $< $(LDFLAGS)
	@echo ""
	@echo "编译完成: $(TARGET)"
	@echo ""

clean:
	rm -f $(TARGET)
	@echo "清理完成"

run: $(TARGET)
	./$(TARGET)

# 帮助信息
help:
	@echo "可用目标:"
	@echo "  make        - 编译程序"
	@echo "  make clean  - 清理编译文件"
	@echo "  make run    - 编译并运行"