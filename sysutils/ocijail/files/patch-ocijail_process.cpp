--- ocijail/process.cpp.orig	2026-09-01 09:14:54 UTC
+++ ocijail/process.cpp
@@ -207,6 +207,26 @@ void process::validate() {
     }
 }
 
+void process::create_cwd() {
+    std::error_code ec;
+    if (fs::is_directory(cwd_, ec)) {
+        return;
+    }
+    // Make each missing directory in turn. The root is left out, since
+    // mkdir("/") fails with EISDIR rather than EEXIST.
+    fs::path cwd{cwd_};
+    fs::path path = cwd.root_path();
+    for (const auto& part : cwd.relative_path()) {
+        path /= part;
+        if (::mkdir(path.c_str(), 0755) < 0 && errno != EEXIST) {
+            throw std::system_error{
+                errno,
+                std::system_category(),
+                "error creating directory " + path.string()};
+        }
+    }
+}
+
 std::tuple<int, int, int> process::pre_start() {
     int stdin_fd, stdout_fd, stderr_fd;
     if (terminal_ && console_socket_) {
@@ -292,7 +312,7 @@ void process::exec(int stdin_fd, int stdout_fd, int st
     if (chdir(cwd_.c_str()) < 0) {
         throw std::system_error{errno,
                                 std::system_category(),
-                                "error changing directory to" + cwd_};
+                                "error changing directory to " + cwd_};
     }
 
     // Unblock signals
