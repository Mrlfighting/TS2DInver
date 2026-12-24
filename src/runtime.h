#pragma once
#include "constant.h"
#include <algorithm>
#include <cmath>
#include <complex>
#include <cstdint>
#include <fstream>
#include <filesystem>
#include <iomanip>
#include <iostream>
#include <sstream>
#include <vector>
#include <stdexcept>
#include <limits>
#include <string>

namespace f90 {
using Z = std::complex<double>;
static_assert(sizeof(Z)==16);
namespace fs = std::filesystem;

// 移植层封装一基下标、列主序和文件读写。传给 MKL 的 data() 指向首个元素，调用方无需为一基索引再偏移。
// Fortran contiguous column-major arrays. Extents exclude the 1-based offset.
template<class T> class Array {
    std::vector<T> v;
    size_t rows=0, cols=0, layers=0;
public:
    Array()=default;
    explicit Array(size_t n,size_t m=1,size_t k=1) { allocate(n,m,k); }
    void allocate(size_t n,size_t m=1,size_t k=1) {
        if ((m && n>v.max_size()/m) || (k && n*m>v.max_size()/k))
            throw std::length_error("Array extent");
        rows=n; cols=m; layers=k;
        v.resize(n*m*k);
    }
    void release() { std::vector<T>().swap(v); rows=cols=layers=0; }
    size_t size() const { return v.size(); }
    T* data() { return v.data(); }
    const T* data() const { return v.data(); }
    Array& operator=(T value) { std::fill(v.begin(),v.end(),value); return *this; }
    void negate() { for(auto& x:v) x=-x; }
    const T& operator()(size_t i,size_t j=1,size_t k=1) const {
        if(i-1>=rows || j-1>=cols || k-1>=layers)
            throw std::out_of_range("Fortran index ("+std::to_string(i)+","+std::to_string(j)+","+std::to_string(k)+") in "+std::to_string(rows)+"x"+std::to_string(cols)+"x"+std::to_string(layers));
        return v[i-1+rows*((j-1)+cols*(k-1))];
    }
    T& operator()(size_t i,size_t j=1,size_t k=1) {
        return const_cast<T&>(static_cast<const Array&>(*this)(i,j,k));
    }
};
using I = Array<int>;
using R = Array<double>;
using C = Array<Z>;
using Handle = Array<void*>;
template<class T> inline T square(T x) { return x*x; }

double cpu_time(); // defined in runtime.cpp using Windows process time
class Input {
    std::ifstream in;
    std::string file;
public:
    explicit Input(std::string path):in(path),file(path) {
        if(!in) throw std::runtime_error("Cannot open "+file);
    }
    std::string line() {
        std::string s;
        if(!std::getline(in,s)) throw std::runtime_error("Unexpected EOF in "+file);
        return s;
    }
    void skip() { line(); }
    template<class... T> void read(T&... values) {
        std::string s;
        do { s=line(); } while(s.find_first_not_of(" \t\r")==std::string::npos);
        std::replace(s.begin(),s.end(),',',' ');
        for(size_t i=1;i+1<s.size();++i)
            if((s[i]=='D'||s[i]=='d') && (std::isdigit((unsigned char)s[i-1])||s[i-1]=='.')) s[i]='E';
        std::istringstream row(s);
        if(!(row >> ... >> values)) throw std::runtime_error("Invalid record in "+file+": "+s);
    }
    template<class T> void list(Array<T>& a,int n,int row=0) {
        int j=1;
        while(j<=n) {
            auto s=line();
            std::replace(s.begin(),s.end(),',',' ');
            std::replace(s.begin(),s.end(),'D','E');
            std::replace(s.begin(),s.end(),'d','e');
            std::istringstream record(s);
            while(j<=n) {
                record>>std::ws;
                if(record.eof()) break;
                if(!(record>>(row?a(row,j):a(j)))) throw std::runtime_error("Invalid list in "+file);
                ++j;
            }
        }
    }
    void close() { in.close(); }
};
inline std::ofstream output(const std::string& file,bool append=false) {
    std::ofstream out;
    out.exceptions(std::ios::failbit|std::ios::badbit);
    out.open(file,append?std::ios::app:std::ios::trunc);
    out<<std::setprecision(15);
    return out;
}
template<class... T> void record(std::ostream& out,const T&... x) {
    ((out<<' '<<x),...);
    out<<'\n';
}
inline void move_file(const fs::path& file,const fs::path& dir) {
    fs::rename(file,dir/file.filename());
}
// 按扩展名归档当前工作目录中的文件。每次计算必须使用独立目录，避免移动其他任务的输入输出。
inline void move_extensions(const std::string& dir,std::initializer_list<std::string> ext) {
    std::vector<fs::path> items;
    for(auto& entry:fs::directory_iterator("."))
        if(entry.is_regular_file() && std::find(ext.begin(),ext.end(),entry.path().extension().string())!=ext.end())
            items.push_back(entry.path());
    for(auto& path:items) move_file(path,dir);
}
}
