<style>
p,
li {
	font-size: 18px;
}
</style>
# Cover Allocate Select
基于动态算力分配和求解目标选优的分支覆盖工具。

### 1. 快速构建 
target_input.txt 里输入待测函数所在文件路径和待测函数的名字，然后按照以下步骤在项目根目录下运行
```bash
rm -rf build && cmake -S . -B build && cmake --build build
```

```bash
python3 src/coverage_algorithm.py （-可选项）
```

### 3. 查看结果
命令行会有分支覆盖率等信息的输出，测试生成的有效输入将保存在 `output/effective_input.txt` 中。


