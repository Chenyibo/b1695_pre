FROM gcc:12-bookworm

# Install basic development tools
RUN apt-get update && apt-get install -y \
    make \
    netcat-traditional \
    vim \
    gdb \
    && rm -rf /var/lib/apt/lists/*

# Set working directory
WORKDIR /workspace

# Copy project files
COPY . .

# Default to interactive shell
CMD ["/bin/bash"]