import os

def generate_codes_md():
    # 定义输出文件名
    output_filename = "codes.md"
    # 定义需要查找的文件后缀
    target_extensions = ('.cpp', '.h')

    # 获取当前目录
    current_dir = os.getcwd()

    # 计数器
    count = 0

    print(f"正在扫描目录: {current_dir} ...")

    try:
        with open(output_filename, 'w', encoding='utf-8') as md_file:
            # 写入总标题
            md_file.write(f"# 项目代码汇总\n\n生成的目录路径: `{current_dir}`\n\n---\n\n")

            # 遍历当前目录下的所有文件
            # 如果需要包含子文件夹（递归），请将 os.listdir 替换为 os.walk 的逻辑
            files = [f for f in os.listdir(current_dir) if os.path.isfile(os.path.join(current_dir, f))]

            # 为了整洁，可以按文件名排序
            files.sort()

            for filename in files:
                if filename.lower().endswith(target_extensions):
                    print(f"正在处理: {filename}")

                    # 写入 Markdown 二级标题（文件名）
                    md_file.write(f"## {filename}\n\n")

                    # 尝试读取文件内容
                    try:
                        with open(filename, 'r', encoding='utf-8') as code_file:
                            content = code_file.read()
                    except UnicodeDecodeError:
                        # 如果 UTF-8 读取失败，尝试 GBK (针对某些 Windows 环境)
                        try:
                            with open(filename, 'r', encoding='gbk') as code_file:
                                content = code_file.read()
                        except Exception as e:
                            content = f"// 无法读取文件编码: {e}"

                    # 写入代码块
                    # 根据后缀判断 markdown 的语言标签
                    lang = 'cpp' if filename.endswith('.cpp') or filename.endswith('.h') else ''

                    md_file.write(f"```{lang}\n")
                    md_file.write(content)
                    # 确保代码块正确结束，防止文件末尾没有换行符导致格式错误
                    if content and not content.endswith('\n'):
                        md_file.write("\n")
                    md_file.write("```\n\n")
                    md_file.write("---\n\n") # 文件之间的分隔线

                    count += 1

        print(f"\n成功! 已将 {count} 个文件的内容写入 {output_filename}")

    except IOError as e:
        print(f"写入文件失败: {e}")

if __name__ == "__main__":
    generate_codes_md()