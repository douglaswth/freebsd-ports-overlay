--- ocijail/process.h.orig	2026-09-01 09:14:54 UTC
+++ ocijail/process.h
@@ -23,6 +23,10 @@ struct process {
     // Validate the command and throw an error if its not found
     void validate();
 
+    // Create the working directory if it is missing, as runc and crun
+    // do. Call this inside the jail, before switching user.
+    void create_cwd();
+
     // Call this before start - return value is three file descriptors for
     // stdin, stdout, stderr
     std::tuple<int, int, int> pre_start();
