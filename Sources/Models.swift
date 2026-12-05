import Foundation

enum Genres {
    static let names: [Int: String] = [
        28: "Action", 12: "Adventure", 16: "Animation", 35: "Comedy", 80: "Crime", 99: "Documentary",
        18: "Drama", 10751: "Family", 14: "Fantasy", 36: "History", 27: "Horror", 10402: "Music",
        9648: "Mystery", 10749: "Romance", 878: "Sci-Fi", 53: "Thriller", 10770: "TV Movie",
        10752: "War", 37: "Western", 10759: "Action & Adventure", 10762: "Kids", 10763: "News",
        10764: "Reality", 10765: "Sci-Fi & Fantasy", 10766: "Soap", 10767: "Talk", 10768: "War & Politics"
    ]
}

struct Genre: Codable { let id: Int; let name: String }

struct Title: Codable {
    let id: Int
    let mediaType: String?
    let title: String?
    let name: String?
    let overview: String?
    let posterPath: String?
    let backdropPath: String?
    let genreIds: [Int]?
    let releaseDate: String?
    let firstAirDate: String?
}

struct Page: Codable { let results: [Title] }

/// Normalized card item (also what the local watchlist stores).
struct Item: Codable, Equatable {
    let id: Int
    let type: String
    let title: String
    let poster: String?
    let back: String?
    let sub: String
    let year: String
    let overview: String

    init(_ t: Title, defaultType: String?) {
        id = t.id
        type = t.mediaType ?? defaultType ?? (t.title != nil ? "movie" : "tv")
        title = t.title ?? t.name ?? ""
        poster = t.posterPath
        back = t.backdropPath
        sub = (t.genreIds ?? []).prefix(2).compactMap { Genres.names[$0] }.joined(separator: " · ")
        year = String((t.releaseDate ?? t.firstAirDate ?? "").prefix(4))
        overview = t.overview ?? ""
    }
}

struct CastMember: Codable { let name: String; let character: String? }
struct Credits: Codable { let cast: [CastMember]? }
struct SeasonInfo: Codable { let seasonNumber: Int; let name: String?; let episodeCount: Int? }

struct Detail: Codable {
    let id: Int
    let title: String?
    let name: String?
    let tagline: String?
    let overview: String?
    let posterPath: String?
    let backdropPath: String?
    let genres: [Genre]?
    let releaseDate: String?
    let firstAirDate: String?
    let runtime: Int?
    let episodeRunTime: [Int]?
    let voteAverage: Double?
    let seasons: [SeasonInfo]?
    let credits: Credits?
    let recommendations: Page?
}

struct Episode: Codable {
    let episodeNumber: Int
    let name: String?
    let overview: String?
    let stillPath: String?
}
struct Season: Codable { let episodes: [Episode]? }

extension Item {
    init(id: Int, type: String, title: String, poster: String?, back: String?, sub: String, year: String, overview: String) {
        self.id = id; self.type = type; self.title = title; self.poster = poster
        self.back = back; self.sub = sub; self.year = year; self.overview = overview
    }
    func with(sub newSub: String) -> Item {
        return Item(id: id, type: type, title: title, poster: poster, back: back, sub: newSub, year: year, overview: overview)
    }
}

extension Item {
    /// Built from a TMDB detail reply (used when another device's library / history arrives: the server only stores ids).
    init(detail d: Detail, type: String) {
        id = d.id
        self.type = type
        title = d.title ?? d.name ?? ""
        poster = d.posterPath
        back = d.backdropPath
        sub = (d.genres ?? []).prefix(2).map { $0.name }.joined(separator: " · ")
        year = String((d.releaseDate ?? d.firstAirDate ?? "").prefix(4))
        overview = d.overview ?? ""
    }
}
