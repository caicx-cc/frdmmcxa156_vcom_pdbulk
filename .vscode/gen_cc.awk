function escape_json(s,   i, c, out) {
    out = ""
    for (i = 1; i <= length(s); i++) {
        c = substr(s, i, 1)
        if (c == "\\") out = out "\\\\"
        else if (c == "\"") out = out "\\\""
        else if (c == "\b") out = out "\\b"
        else if (c == "\f") out = out "\\f"
        else if (c == "\n") out = out "\\n"
        else if (c == "\r") out = out "\\r"
        else if (c == "\t") out = out "\\t"
        else out = out c
    }
    return out
}

BEGIN { print "[" }
/arm-none-eabi-gcc .* -c / {
    if (found) print ",";
    found = 1;
    
    # Clean up the line (remove CR)
    gsub(/\r/, "", $0); 
    
    # The command is the whole line
    cmd = $0;
    
    # Extract the file path. It is the last argument.
    file = $NF;
    
    # Remove quotes from file
    gsub(/"/, "", file);
    
    # Convert path separators from \ to /
    gsub(/\\/, "/", cmd);
    gsub(/\\/, "/", file);
    
    cmd = escape_json(cmd);
    file = escape_json(file);
    
    # Use BUILD_DIR environment variable, default to current dir if not set
    build_dir = ENVIRON["BUILD_DIR"];
    if (build_dir == "") build_dir = ".";
    gsub(/\\/, "/", build_dir);
    
    safe_build_dir = escape_json(build_dir);
    
    print "  {";
    print "    \"directory\": \"" safe_build_dir "\",";
    print "    \"command\": \"" cmd "\",";
    print "    \"file\": \"" file "\"";
    printf "  }";
}
END { print "\n]" }
