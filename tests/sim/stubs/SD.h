#pragma once
// La tarjeta SD es una carpeta del PC (g_raizSd).
#include <dirent.h>
#include <sys/stat.h>

#include <memory>
#include <string>
#include <vector>

#include "Arduino.h"
#include "SPI.h"

extern std::string g_raizSd;
extern bool g_haySd;

class File {
 public:
  File() {}
  static File archivo(const std::string& ruta, const char* modo) {
    File f;
    FILE* h = fopen((g_raizSd + ruta).c_str(), modo);
    if (!h) return f;
    f.d_ = std::make_shared<D>();
    f.d_->h = h;
    f.d_->ruta = ruta;
    return f;
  }
  static File carpeta(const std::string& ruta) {
    File f;
    DIR* dir = opendir((g_raizSd + ruta).c_str());
    if (!dir) return f;
    f.d_ = std::make_shared<D>();
    f.d_->ruta = ruta;
    f.d_->dir = true;
    for (dirent* e; (e = readdir(dir));)
      if (strcmp(e->d_name, ".") && strcmp(e->d_name, "..")) f.d_->hijos.push_back(e->d_name);
    closedir(dir);
    return f;
  }
  explicit operator bool() const { return d_ && (d_->h || d_->dir); }
  size_t print(const char* t) { return d_ && d_->h ? fwrite(t, 1, strlen(t), d_->h) : 0; }
  size_t read(uint8_t* b, size_t n) { return d_ && d_->h ? fread(b, 1, n, d_->h) : 0; }
  size_t size() {
    if (!d_ || !d_->h) return 0;
    long p = ftell(d_->h);
    fseek(d_->h, 0, SEEK_END);
    long s = ftell(d_->h);
    fseek(d_->h, p, SEEK_SET);
    return static_cast<size_t>(s);
  }
  bool seek(size_t p) { return d_ && d_->h && fseek(d_->h, static_cast<long>(p), SEEK_SET) == 0; }
  void close() {
    if (d_ && d_->h) { fclose(d_->h); d_->h = nullptr; }
    d_.reset();
  }
  bool isDirectory() const { return d_ && d_->dir; }
  const char* name() const {  // como en el núcleo 2.x del ESP32: solo el nombre
    if (!d_) return "";
    size_t k = d_->ruta.rfind('/');
    return d_->ruta.c_str() + (k == std::string::npos ? 0 : k + 1);
  }
  File openNextFile() {
    if (!d_ || !d_->dir || d_->sig >= d_->hijos.size()) return File();
    std::string r = d_->ruta + "/" + d_->hijos[d_->sig++];
    struct stat st;
    if (stat((g_raizSd + r).c_str(), &st) == 0 && S_ISDIR(st.st_mode)) return carpeta(r);
    return archivo(r, "r");
  }

 private:
  struct D {
    FILE* h = nullptr;
    bool dir = false;
    std::string ruta;
    std::vector<std::string> hijos;
    size_t sig = 0;
    ~D() { if (h) fclose(h); }
  };
  std::shared_ptr<D> d_;
};

namespace fs {
struct FS {
  File open(const char* ruta, const char* modo = FILE_READ) {
    if (!g_haySd) return File();
    struct stat st;
    if (stat((g_raizSd + ruta).c_str(), &st) == 0 && S_ISDIR(st.st_mode)) return File::carpeta(ruta);
    return File::archivo(ruta, modo);
  }
  bool exists(const char* ruta) {
    struct stat st;
    return g_haySd && stat((g_raizSd + ruta).c_str(), &st) == 0;
  }
  bool mkdir(const char* ruta) { return g_haySd && ::mkdir((g_raizSd + ruta).c_str(), 0755) == 0; }
};
}  // namespace fs

struct SDFS : fs::FS {
  bool begin(uint8_t, SPIClass&, uint32_t) { return g_haySd; }
};
extern SDFS SD;
