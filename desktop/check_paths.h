#pragma once
#include <QCoreApplication>
#include <QDir>
#include <stdexcept>

// 仅供桌面回归测试使用。out/desktop 下的检查程序将输出与用户的 out/jobs 分开。
inline QString checkDirectory(const QString &name) {
    const auto path=QDir::cleanPath(QCoreApplication::applicationDirPath()+"/../tests/"+name);
    if(!QDir().mkpath(path)) throw std::runtime_error("Cannot create test directory");
    return path;
}
