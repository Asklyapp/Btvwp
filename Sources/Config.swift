import Foundation

enum Config {
    static let tmdbToken = "eyJhbGciOiJIUzI1NiJ9.eyJhdWQiOiIyZDVkYjdiMWRhOWUxM2U1NWY2Mzk1MDUwMDU0ZDU3ZSIsIm5iZiI6MTc5MTM1MzY5NS4zMzcsInN1YiI6IjZhYzVlMzVmMjFiOThjYTJkMDk1ZGVlNSIsInNjb3BlcyI6WyJhcGlfcmVhZCJdLCJ2ZXJzaW9uIjoxfQ.m0XHF75Cpnlqzw7N1_cSlJqWPzIya-L6laKRYeMJfOo"
    static let supabaseURL = "https://mqgvqzfxjinjoxipcijy.supabase.co"
    static let supabaseKey = "eyJhbGciOiJIUzI1NiIsInR5cCI6IkpXVCJ9.eyJpc3MiOiJzdXBhYmFzZSIsInJlZiI6Im1xZ3ZxemZ4amluam94aXBjaWp5Iiwicm9sZSI6ImFub24iLCJpYXQiOjE3OTEzNTY0MzMsImV4cCI6MjEwNjkzMjQzM30.gkzi_OfhGJluOakGdDI_DsWbU03bGsKnOeadGUUngic"
    /// BlueBerry ID: the same Supabase project as BlueBerry Music (accounts, Up Next + watch history sync).
    /// Run Backend/backend_tv.sql in that project once. (The anon key is public by design; row security protects the data.)
    static let idURL = "https://bzlbyagjpblzgeiixyud.supabase.co"
    static let idKey = "eyJhbGciOiJIUzI1NiIsInR5cCI6IkpXVCJ9.eyJpc3MiOiJzdXBhYmFzZSIsInJlZiI6ImJ6bGJ5YWdqcGJsemdlaWl4eXVkIiwicm9sZSI6ImFub24iLCJpYXQiOjE3NzMzMDEwMTYsImV4cCI6MjA4ODg3NzAxNn0.HJp0_O2jf286nFwaQwecn0M1OIuNu9TDz_S3RBwXDZM"
    /// Origin the trailer iframe is embedded from (sent as the referrer).
    /// Set this to the domain your web version was hosted on if the trailer provider checks it.
    static let embedOrigin = "https://example.com"
}
