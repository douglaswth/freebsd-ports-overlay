--- ocijail/create.cpp.orig	2026-09-01 09:14:54 UTC
+++ ocijail/create.cpp
@@ -105,7 +105,7 @@ void create::run() {
         throw std::system_error{
             errno,
             std::system_category(),
-            "error changing directory to" + bundle_path_.string()};
+            "error changing directory to " + bundle_path_.string()};
     }
 
     auto config_path = bundle_path_ / "config.json";
@@ -559,12 +559,14 @@ void create::run() {
                 throw std::system_error{
                     errno,
                     std::system_category(),
-                    "error changing directory to" + root_path.string()};
+                    "error changing directory to " + root_path.string()};
             }
             hook::run_hooks(app_, config_hooks, "createContainer", state);
 
-            // Enter the jail and set the requested working directory.
+            // Enter the jail and create the working directory if it is
+            // missing.
             j.attach();
+            proc.create_cwd();
 
             // Validate the process executable exists and can be executed
             proc.validate();
